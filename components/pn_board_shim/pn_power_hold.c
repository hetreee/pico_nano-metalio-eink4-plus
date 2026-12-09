/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_power_hold.c — 板级“电源保持”（TCA 共享轨锁存 + CX25601N 电源通路）
 *
 * 中文：见 pn_power_hold.h 的说明。这里只做两件事，全部走共享 I2C 总线锁：
 *   1) 让 TCA9555 Port1 输出锁存停在运行态（P1.3 关机脉冲=0、P1.2/P1.4 共享轨=1），
 *      并在运行期周期复检，被改回非运行态就重新断言；
 *   2) 上电后按官方 boards/common/power/cx25601n 的口径配置一次 CX25601N：
 *      关闭插线时的自动 D+/D- 检测、HIZ=0、关闭 I2C 看门狗、限流并打开充电。
 *      官方固件每次开机都做这件事，本工程此前一个充电器寄存器都没写过，插拔
 *      USB 时充电器停在出厂默认态。
 *
 * 断言的可信度来自“回读输出锁存”，不是软件缓存：板级函数每次都读 TCA 输出寄存器
 * 0x03，漂移就重写，写完再读一次确认；本文件负责在 TCA 未就绪/写失败时按
 * 200 ms × 10 次重试，并把 before/want/after/ok 打进 PWRHOLD 日志。
 * The assert is verified against the TCA output latch (0x03), not a software cache;
 * this file retries (200 ms x 10) while the expander is not ready or a write fails.
 *
 * English: see pn_power_hold.h. Two jobs only, both through the shared I2C lock:
 *   1) keep the TCA9555 Port1 output latch in the running state (P1.3 shutdown
 *      pulse = 0, P1.2/P1.4 shared rails = 1) and re-assert it periodically;
 *   2) configure the CX25601N once, the way the vendor's
 *      boards/common/power/cx25601n does: auto D+/D- detection off, HIZ=0, I2C
 *      watchdog off, input/charge current limited, charging enabled.
 */

#include "pn_power_hold.h"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "epd_board_adapter.h"
#include "shared_i2c_bus.h"

#define TAG "PWRHOLD"

/* 共享 I2C：与面板 / 触摸 / TPS / IO 扩展器 / 电量计同一把总线锁 */
#define PWRHOLD_I2C_PORT I2C_NUM_1
#define PWRHOLD_LOCK_MS 100
#define PWRHOLD_I2C_TIMEOUT_MS 50

/* 断言重试：TCA 未就绪或读写失败时每 200 ms 再试，共 10 次（约 2 s）。
 * Assert retry: 200 ms apart, 10 attempts, while the expander is not ready or an
 * I2C read/write fails. */
#define PWRHOLD_ASSERT_RETRIES 10
#define PWRHOLD_ASSERT_RETRY_MS 200

/* CX25601N（0x6B）：寄存器语义与官方 boards/common/power/cx25601n/cx25601n.cc 同源 */
#define CHG_ADDR 0x6B
#define CHG_REG_ICHG_LO 0x02
#define CHG_REG_ICHG_HI 0x03
#define CHG_REG_IINDPM_LO 0x06
#define CHG_REG_IINDPM_HI 0x07
#define CHG_REG_CHG_TMR 0x15
#define CHG_REG_CHG_CTRL1 0x16
#define CHG_REG_PART_INFO 0x38

#define CHG_ICHG_STEP_MA 80
#define CHG_IINDPM_STEP_MA 20
#define CHG_ICHG_DEFAULT_MA 500 /* 官方 hw_init_defaults() 的安全档 / vendor safe default */
#define CHG_IINDPM_DEFAULT_MA 500

/* 运行期复检节奏：默认 5 s 一次；日志每 60 s 最多一条，避免刷屏 */
#define PWRHOLD_KEEP_PERIOD_MS 5000
#define PWRHOLD_KEEP_LOG_MIN_MS 60000

static bool s_asserted;      /* 保持已断言到位 / hold asserted */
static bool s_released;      /* 关机流程已放开保持 / released for shutdown */
static bool s_charger_done;  /* 充电器电源通路已配置 / charger path configured */
static TaskHandle_t s_keep_task;
static int64_t s_keep_log_us;

/* ---------------------------------------------------------------- I2C 原语 */

static esp_err_t chg_read(uint8_t reg, uint8_t* val) {
    if (val == NULL) return ESP_ERR_INVALID_ARG;
    if (!shared_i2c_bus_lock(PWRHOLD_LOCK_MS)) return ESP_ERR_TIMEOUT;
    const esp_err_t err = shared_i2c_bus_transmit_receive_locked(PWRHOLD_I2C_PORT, CHG_ADDR, &reg, 1, val, 1,
                                                                 PWRHOLD_I2C_TIMEOUT_MS);
    shared_i2c_bus_unlock();
    return err;
}

static esp_err_t chg_write(uint8_t reg, uint8_t val) {
    if (!shared_i2c_bus_lock(PWRHOLD_LOCK_MS)) return ESP_ERR_TIMEOUT;
    const esp_err_t err =
        shared_i2c_bus_write_reg_locked(PWRHOLD_I2C_PORT, CHG_ADDR, reg, &val, 1, PWRHOLD_I2C_TIMEOUT_MS);
    shared_i2c_bus_unlock();
    return err;
}

/** 读-改-写一个位域；mask/shift 与官方 cx25601n.cc 的 update_bits 同义 */
static esp_err_t chg_update(uint8_t reg, uint8_t mask, uint8_t shift, uint8_t field) {
    uint8_t cur = 0;
    esp_err_t err = chg_read(reg, &cur);
    if (err != ESP_OK) return err;
    const uint8_t next = (uint8_t)((cur & (uint8_t)~(mask << shift)) | ((field & mask) << shift));
    if (next == cur) return ESP_OK;
    return chg_write(reg, next);
}

/* ------------------------------------------------- 充电器电源通路（官方口径） */

static esp_err_t charger_set_ichg_ma(uint32_t ma) {
    uint32_t code = ma / CHG_ICHG_STEP_MA;
    if (code < 1) code = 1;
    if (code > 38) code = 38;
    esp_err_t err = chg_update(CHG_REG_ICHG_LO, 0x03, 6, (uint8_t)(code & 0x03));
    if (err == ESP_OK) err = chg_update(CHG_REG_ICHG_HI, 0x0F, 0, (uint8_t)((code >> 2) & 0x0F));
    return err;
}

static esp_err_t charger_set_iindpm_ma(uint32_t ma) {
    uint32_t code = ma / CHG_IINDPM_STEP_MA;
    if (code > 150) code = 150; /* 官方上限 3000 mA / 20 mA 步进 */
    esp_err_t err = chg_update(CHG_REG_IINDPM_LO, 0x0F, 4, (uint8_t)(code & 0x0F));
    if (err == ESP_OK) err = chg_update(CHG_REG_IINDPM_HI, 0x0F, 0, (uint8_t)((code >> 4) & 0x0F));
    return err;
}

/**
 * 按官方 hw_init_defaults() 的顺序配置电源通路相关位（不写厂商私有寄存器，
 * 也不改 VREG/ITERM，那两项保持芯片出厂值即安全）。
 * Configure only the power-path bits in the vendor's order; vendor-private registers
 * and VREG/ITERM are left untouched, their defaults are already safe.
 */
static esp_err_t charger_power_path_apply(void) {
    uint8_t part = 0;
    esp_err_t err = chg_read(CHG_REG_PART_INFO, &part);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "assert charger: no CX25601N @0x%02X (%s), skip", CHG_ADDR, esp_err_to_name(err));
        return err;
    }

    /* 插线时不再自动做 D+/D- 检测：这条是官方对“USB 插入瞬态”的直接抑制 */
    err = chg_update(CHG_REG_CHG_TMR, 0x01, 6, 0);
    if (err == ESP_OK) err = chg_update(CHG_REG_CHG_CTRL1, 0x03, 0, 0); /* I2C 看门狗关 */
    if (err == ESP_OK) err = chg_update(CHG_REG_CHG_CTRL1, 0x01, 4, 0); /* HIZ=0 输入通路有效 */
    if (err == ESP_OK) err = charger_set_ichg_ma(CHG_ICHG_DEFAULT_MA);
    if (err == ESP_OK) err = charger_set_iindpm_ma(CHG_IINDPM_DEFAULT_MA);
    if (err == ESP_OK) err = chg_update(CHG_REG_CHG_CTRL1, 0x01, 5, 1); /* EN_CHG=1 */
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "assert charger PART=0x%02X dpdm=0 hiz=0 wdt=0 ichg=%dmA en_chg=1", part,
                 CHG_ICHG_DEFAULT_MA);
    } else {
        ESP_LOGW(TAG, "assert charger failed: %s", esp_err_to_name(err));
    }
    return err;
}

/* --------------------------------------------------------- 电源保持断言/日志 */

/** 打印一次断言/复检结果；after 为输出锁存回读值 / print one verified hold result */
static void power_hold_report(const char* kind, const char* src, const epd_power_hold_result_t* r, bool warn) {
    const unsigned p13 = ((unsigned)r->after >> 3) & 1u;
    const unsigned p12 = ((unsigned)r->after >> 2) & 1u;
    const unsigned p14 = ((unsigned)r->after >> 4) & 1u;
    if (warn) {
        ESP_LOGW(TAG, "%s src=%s before=0x%02X want=0x%02X after=0x%02X ok=%d wrote=%d (p13=%u p12=%u p14=%u)", kind,
                 src, r->before, r->want, r->after, r->ok ? 1 : 0, r->wrote ? 1 : 0, p13, p12, p14);
    } else {
        ESP_LOGI(TAG, "%s src=%s before=0x%02X want=0x%02X after=0x%02X ok=%d wrote=%d (p13=%u p12=%u p14=%u)", kind,
                 src, r->before, r->want, r->after, r->ok ? 1 : 0, r->wrote ? 1 : 0, p13, p12, p14);
    }
}

/** keep 路径日志限速：60 s 最多一条（复检每 5 s 一次）/ rate-limit keep-path logs */
static bool keep_log_due(void) {
    const int64_t now = esp_timer_get_time();
    if (s_keep_log_us != 0 && now - s_keep_log_us < (int64_t)PWRHOLD_KEEP_LOG_MIN_MS * 1000) {
        return false;
    }
    s_keep_log_us = now;
    return true;
}

/**
 * 带重试的断言：TCA 未就绪（ioexp_ok=false）或板级读写/回读校验失败时，
 * 每 200 ms 再试一次，最多 10 次。失败会打印含错误码的明确日志。
 * rate_limited=true 时（5 s 复检任务）失败日志按 60 s 限速，避免刷屏。
 * Retry wrapper: waits for the expander to come up and re-tries failed
 * reads/writes/verify up to 10 times, 200 ms apart.
 */
static esp_err_t power_hold_assert_retry(const char* src, epd_power_hold_result_t* out, bool rate_limited) {
    esp_err_t last_err = ESP_ERR_INVALID_STATE;
    bool not_ready = false;

    for (int attempt = 1; attempt <= PWRHOLD_ASSERT_RETRIES; ++attempt) {
        if (!epd_board_adapter_ioexp_ok()) {
            not_ready = true;
            last_err = ESP_ERR_INVALID_STATE;
            if (attempt == 1 && (!rate_limited || keep_log_due())) {
                ESP_LOGW(TAG, "assert src=%s tca=not-ready; retry %dms x%d", src, PWRHOLD_ASSERT_RETRY_MS,
                         PWRHOLD_ASSERT_RETRIES);
            }
        } else {
            epd_power_hold_result_t r = {0};
            last_err = epd_board_adapter_power_hold_assert(&r);
            if (last_err == ESP_OK) {
                if (out) *out = r;
                return ESP_OK;
            }
            if (attempt == 1 && (!rate_limited || keep_log_due())) {
                ESP_LOGE(TAG,
                         "assert src=%s tca=FAIL err=%s (0x%X) before=0x%02X want=0x%02X after=0x%02X ok=%d; "
                         "retry %dms x%d",
                         src, esp_err_to_name(last_err), (unsigned)last_err, r.before, r.want, r.after, r.ok ? 1 : 0,
                         PWRHOLD_ASSERT_RETRY_MS, PWRHOLD_ASSERT_RETRIES);
            }
        }
        if (attempt < PWRHOLD_ASSERT_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(PWRHOLD_ASSERT_RETRY_MS));
        }
    }

    if (!rate_limited || keep_log_due()) {
        ESP_LOGE(TAG, "assert src=%s FAILED after %d tries err=%s (0x%X)%s", src, PWRHOLD_ASSERT_RETRIES,
                 esp_err_to_name(last_err), (unsigned)last_err, not_ready ? " (tca never ready)" : "");
    }
    return last_err;
}

/* --------------------------------------------------------------- 对外接口 */

esp_err_t pn_power_hold_assert(const char* why) {
    const char* src = why ? why : "assert";
    s_released = false; /* 显式断言即重新接管保持 / an explicit assert re-arms the hold */

    epd_power_hold_result_t res = {0};
    const esp_err_t err = power_hold_assert_retry(src, &res, false);
    if (err != ESP_OK) {
        /* 重试耗尽：保持未断言，等下一次 keep/事件再试 */
        s_asserted = false;
        return err;
    }
    if (res.skipped) {
        /* 蓝牙电源复位窗口内有意让位；下一次成功断言后会重新打印状态。 */
        s_asserted = false;
        return ESP_OK;
    }

    const bool was_asserted = s_asserted;
    s_asserted = true;
    if (!was_asserted || res.wrote) {
        power_hold_report("assert", src, &res, false);
    }

    /* 充电器电源通路：成功一次就不再重复写；失败则留给下一次 assert/keep 重试 */
    if (!s_charger_done && charger_power_path_apply() == ESP_OK) {
        s_charger_done = true;
    }
    return ESP_OK;
}

esp_err_t pn_power_hold_keep(void) {
    /* 关机流程已放开保持时不再抢回，否则会打断 P1.3 脉冲串。
     * While a shutdown is in progress the keep loop must stay out of the way. */
    if (s_released) {
        return ESP_OK;
    }

    /* 5 s 复检走与开机断言完全相同的“回读锁存 → 漂移重写 → 回读校验”路径，
     * 因此锁存被改回/写丢失也能自愈。
     * The periodic check uses the same verified assert path, so drift self-heals. */
    epd_power_hold_result_t res = {0};
    const esp_err_t err = power_hold_assert_retry("tick", &res, true);
    if (err != ESP_OK) {
        s_asserted = false;
        return err;
    }
    if (res.skipped) {
        s_asserted = false;
        return ESP_OK;
    }
    s_asserted = true;

    if (res.wrote && keep_log_due()) {
        power_hold_report("keep", "tick", &res, true);
    }

    if (!s_charger_done && charger_power_path_apply() == ESP_OK) {
        s_charger_done = true;
    }
    return ESP_OK;
}

void pn_power_hold_release(const char* why) {
    /* 只放开软件保持：不写 TCA，P1.2/P1.4 由 sleep_peripherals/电源流程自己维持。
     * Release only the software hold; never write TCA here, the sleep/power path
     * owns the P1.2/P1.4 latches while the hold is released. */
    ESP_LOGI(TAG, "release src=%s", why ? why : "release");
    s_released = true;
    s_asserted = false;
}

bool pn_power_hold_ready(void) { return s_asserted; }

static void power_hold_keep_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(PWRHOLD_KEEP_PERIOD_MS));
        (void)pn_power_hold_keep();
    }
}

esp_err_t pn_power_hold_start(void) {
    if (s_keep_task != NULL) {
        return ESP_OK;
    }
    if (xTaskCreate(power_hold_keep_task, "pwr_hold", 3072, NULL, 3, &s_keep_task) != pdPASS) {
        s_keep_task = NULL;
        ESP_LOGE(TAG, "keep task create failed");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "keep task started period=%dms", PWRHOLD_KEEP_PERIOD_MS);
    return ESP_OK;
}
