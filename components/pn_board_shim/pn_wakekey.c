/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_wakekey.c — TCA9555 INT#（GPIO2）浅睡唤醒与电源键原始读取。
 *
 * 中文：TCA9555 的 INT# 是开漏、低有效，电源键 P1.7 与加速度计 INT 经线与共享
 * 这条线。浅睡期间 I2C 停止，CPU 读不到 P1.7；把 GPIO2 配成低电平唤醒后，任一
 * 输入变化都能把主控叫醒，醒来再通过 I2C 读 P1.7 判定是不是电源键。
 * 官方固件同样用 GPIO2 + EXT1 ANY_LOW（见 cloudzao_official 的
 * eink4_plus_power_hw.cc: EnableGpio2Wake）。ESP32-S31 的 GPIO0..7 是 RTC IO，
 * 所以 EXT1 可用；EXT1 被占用/不可用时退回普通 GPIO 电平唤醒。
 *
 * English: TCA9555 INT# is open-drain, active low; the power key P1.7 and the
 * accelerometer INT are wired-OR onto it. I2C is stopped in light sleep, so the CPU
 * cannot read P1.7; arming GPIO2 for low-level wake lets any input change wake the
 * SoC, and P1.7 is read over I2C afterwards to decide whether this was the power key.
 * The vendor firmware uses GPIO2 + EXT1 ANY_LOW as well (see EnableGpio2Wake in
 * cloudzao_official/.../eink4_plus_power_hw.cc). GPIO0..7 are RTC IOs on ESP32-S31,
 * so EXT1 is available; fall back to a plain GPIO level wake when it is not.
 */
#include "pn_wakekey.h"

#include <stddef.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
// GPIO_STATUS 是 GPIO0..31 的中断状态锁存；IDF 6.1 不再导出 gpio_intr_ack/
// gpio_intr_clear，这里直接按寄存器语义读状态、写 W1TC 清位。
// GPIO_STATUS is the GPIO0..31 interrupt status latch; IDF 6.1 no longer exports
// gpio_intr_ack/gpio_intr_clear, so read the status and clear it through W1TC.
#include "soc/gpio_struct.h"

#include "read_pico_board.h"
#include "shared_i2c_bus.h"
#include "tca9555.h"

#define TAG "WAKEKEY"

/// TCA9555 固定地址；共享总线由 shared_i2c_bus 持有。/ Fixed TCA9555 address on the shared bus.
#define WAKEKEY_TCA_ADDR 0x20
/// P1.7 电源键，低有效。/ Power key on P1.7, active low.
#define WAKEKEY_POWER_BIT 0x80u
/// INT# 引脚来自板级 Kconfig（本机为 GPIO2）。/ INT# pin from board Kconfig (GPIO2 on this board).
#define WAKEKEY_GPIO ((gpio_num_t)READ_PICO_IOE_INT_GPIO)
/// 只清/建本模块使用的 EXT1 位，不碰其它唤醒源。/ Touch only this module's EXT1 bit.
#define WAKEKEY_GPIO_MASK (1ULL << READ_PICO_IOE_INT_GPIO)
/// 清掉锁存后等待开漏 INT# 被上拉释放的上限与步长；正常一次读口就能释放。
/// / Upper bound and step for the open-drain INT# to rise after the latch is cleared.
#define WAKEKEY_SETTLE_MS 100
#define WAKEKEY_SETTLE_STEP_MS 10

/*
 * SC7A20H（加速度计）的 INT1 与 TCA INT# 是线与关系（官方 config.h：INT1 经 TLR2 与
 * TCA INT 线与，驱动配成开漏低有效 + LIR 锁存）。本移植没有加速度计驱动，芯片若在
 * 上一次运行里锁存过中断，就会一直把 GPIO2 拉低——清 TCA 口也放不开它。这里按官方
 * Accelerometer_ReleaseIntLine()/SilenceSharedInt() 的寄存器序列释放：关 AOI1、关
 * INT1 路由、清锁存，再把 INT1 恢复成推挽高有效（空闲驱高），并保留 1 Hz 采样避免
 * 掉进 PD 把共享线钳死。
 *
 * English: the SC7A20H accelerometer INT1 is wired-OR with the TCA INT# (vendor config:
 * open-drain active-low plus LIR latch). This port has no accelerometer driver, so a latch
 * left by an earlier run holds GPIO2 low and no TCA port read can release it. Apply the
 * vendor ReleaseIntLine()/SilenceSharedInt() sequence: disable AOI1 and the INT1 route,
 * clear the latch, then drive INT1 push-pull active-high (idle high) at 1 Hz so power-down
 * cannot clamp the shared line.
 */
#define ACCEL_ADDR_PRIMARY 0x19
#define ACCEL_ADDR_ALT 0x18
#define ACCEL_REG_WHO_AM_I 0x0F
#define ACCEL_REG_CTRL1 0x20
#define ACCEL_REG_CTRL3 0x22
#define ACCEL_REG_CTRL5 0x24
#define ACCEL_REG_CTRL6 0x25
#define ACCEL_REG_AOI1_CFG 0x30
#define ACCEL_REG_AOI1_SRC 0x31
#define ACCEL_I2C_TIMEOUT_MS 50

// GPIO_STATUS/STATUS_W1TC 只覆盖 GPIO0..31；本板 INT# 是 GPIO2。
// / GPIO_STATUS/STATUS_W1TC only cover GPIO0..31; INT# is GPIO2 on this board.
_Static_assert(READ_PICO_IOE_INT_GPIO < 32, "shared INT pin must be within GPIO0..31");

typedef enum {
    WAKEKEY_METHOD_NONE = 0,
    WAKEKEY_METHOD_EXT1,
    WAKEKEY_METHOD_GPIO,
} wakekey_method_t;

static wakekey_method_t s_method = WAKEKEY_METHOD_NONE;

/// 把 INT# 配成输入、上拉、无中断；睡眠前后都要先恢复成普通数字输入。
/// / Make INT# an input with pull-up and no interrupt; also restores digital input after sleep.
static esp_err_t configure_int_pin(void) {
    const gpio_config_t io = {
        .pin_bit_mask = WAKEKEY_GPIO_MASK,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&io);
}

static esp_err_t probe_tca_locked(void) {
    return shared_i2c_bus_probe_locked((i2c_port_t)READ_PICO_I2C_PORT, WAKEKEY_TCA_ADDR, 100);
}

/// 在已持锁的共享总线上写一个加速度计寄存器。/ Write one accelerometer register on the locked bus.
static bool accel_write_locked(uint8_t addr, uint8_t reg, uint8_t value) {
    return shared_i2c_bus_write_reg_locked((i2c_port_t)READ_PICO_I2C_PORT, addr, reg, &value, 1,
                                           ACCEL_I2C_TIMEOUT_MS) == ESP_OK;
}

/// 在已持锁的共享总线上读一个加速度计寄存器。/ Read one accelerometer register on the locked bus.
static bool accel_read_locked(uint8_t addr, uint8_t reg, uint8_t *value) {
    return shared_i2c_bus_read_reg_stop_locked((i2c_port_t)READ_PICO_I2C_PORT, addr, reg, value, 1,
                                               ACCEL_I2C_TIMEOUT_MS) == ESP_OK;
}

/// 释放 SC7A20H 对共享 INT 的钳制；未焊/非该芯片时返回 ESP_ERR_NOT_FOUND。
/// / Release the SC7A20H clamp on the shared INT; ESP_ERR_NOT_FOUND when absent or not that chip.
static esp_err_t silence_accel_int_locked(void) {
    static const uint8_t addrs[2] = {ACCEL_ADDR_PRIMARY, ACCEL_ADDR_ALT};
    for (int i = 0; i < 2; ++i) {
        const uint8_t addr = addrs[i];
        uint8_t who = 0;
        if (!accel_read_locked(addr, ACCEL_REG_WHO_AM_I, &who)) {
            continue;
        }
        // 官方认可的全部 SC7A20H/LIS2DH 系列 WHO_AM_I。/ Every WHO_AM_I the vendor accepts.
        if (who != 0x11 && who != 0x33 && who != 0x32 && who != 0x44) {
            continue;
        }
        (void)accel_write_locked(addr, ACCEL_REG_AOI1_CFG, 0x00); // 关 AOI1 / no activity interrupt
        (void)accel_write_locked(addr, ACCEL_REG_CTRL3, 0x00);    // INT1 无中断源 / no source on INT1
        (void)accel_write_locked(addr, ACCEL_REG_CTRL5, 0x00);    // 关 LIR 锁存 / latch off
        uint8_t src = 0;
        (void)accel_read_locked(addr, ACCEL_REG_AOI1_SRC, &src); // 读清残留锁存 / drop a stale latch
        (void)accel_write_locked(addr, ACCEL_REG_CTRL1, 0x10);   // ODR=1 Hz，避免 PD / stay out of power-down
        (void)accel_write_locked(addr, ACCEL_REG_CTRL6, 0x00);   // INT1 推挽高有效=空闲驱高 / idle drives high
        return ESP_OK;
    }
    return ESP_ERR_NOT_FOUND;
}

/*
 * 中文：清共享 INT 的挂起状态。这里有四个“pending”来源，必须一起清：
 *   1) 本机 GPIO2 的中断状态锁存（GPIO_STATUS 位 2）—— 没有 ISR，但旧配置可能留下；
 *   2) TCA9555 的 INT# 锁存 —— 它是“读输入口才释放”的，电源键/音量键/加速度计在 P1，
 *      而睡眠循环只读 P0（卡检测），所以 P1 的事件会一直把 GPIO2 拉低；
 *   3) SC7A20H 的 INT1 与 TCA INT# 线与，锁存后只有读 AOI1_SRC 才释放（见下方静默序列）；
 *   4) 开漏线由上拉拉高需要时间 —— 清完要复查电平，等它真的空闲高。
 * 返回清后 GPIO2 电平：1=空闲高，0=仍被拉低（按键按住或外部故障）。
 *
 * English: clear the shared INT pending state. Four sources must all be cleared:
 *   1) the local GPIO2 interrupt-status latch (GPIO_STATUS bit 2) — no ISR is used, but an
 *      older configuration can leave it set;
 *   2) the TCA9555 INT# latch — it is released only by reading the input ports, and the
 *      power/volume keys sit on P1 while the sleep loop reads only P0 for card detect, so a
 *      P1 event keeps GPIO2 low indefinitely;
 *   3) the SC7A20H INT1 is wired-OR with the TCA INT# and only releases on an AOI1_SRC read
 *      (see the silence sequence below);
 *   4) the open-drain line needs time to rise after the latch is released.
 * Returns the GPIO2 level after clearing: 1=idle high, 0=still asserted.
 */
int pn_board_wakekey_clear_pending(void) {
    // 1) 关掉本引脚中断并清状态位，旧沿不能带进浅睡。/ Disable this pin's interrupt and drop its status bit.
    (void)gpio_intr_disable(WAKEKEY_GPIO);
    const uint32_t before = (uint32_t)GPIO.status.status_interrupt & (uint32_t)WAKEKEY_GPIO_MASK;
    GPIO.status_w1tc.status_w1tc = (uint32_t)WAKEKEY_GPIO_MASK;
    const uint32_t after = (uint32_t)GPIO.status.status_interrupt & (uint32_t)WAKEKEY_GPIO_MASK;

    // 2) 读两个输入口，释放 TCA9555 的锁存中断。/ Read both input ports to release the expander latch.
    uint8_t p0 = 0;
    uint8_t p1 = 0;
    const esp_err_t p0_err = tca9555_read_input(0, &p0);
    const esp_err_t p1_err = tca9555_read_input(1, &p1);

    // 3) 线仍为低时释放加速度计对共享 INT 的钳制，再复查。
    // / While the line is still low, release the accelerometer clamp on the shared INT.
    const char *accel_state = "skip";
    if (gpio_get_level(WAKEKEY_GPIO) == 0) {
        if (shared_i2c_bus_lock(100)) {
            const esp_err_t accel = silence_accel_int_locked();
            shared_i2c_bus_unlock();
            accel_state = accel == ESP_OK ? "ok" : accel == ESP_ERR_NOT_FOUND ? "none" : "err";
        } else {
            accel_state = "busy";
        }
    }

    // 4) 等上拉把开漏线释放；正常情况下第一次读就已经是高。
    // / Wait for the pull-up to release the open-drain line; normally it is already high.
    int level = gpio_get_level(WAKEKEY_GPIO) != 0;
    for (int waited = 0; level == 0 && waited < WAKEKEY_SETTLE_MS; waited += WAKEKEY_SETTLE_STEP_MS) {
        vTaskDelay(pdMS_TO_TICKS(WAKEKEY_SETTLE_STEP_MS));
        level = gpio_get_level(WAKEKEY_GPIO) != 0;
    }

    const char *read_state = (p0_err != ESP_OK && p1_err != ESP_OK) ? "p0p1"
                             : (p0_err != ESP_OK)                  ? "p0"
                             : (p1_err != ESP_OK)                  ? "p1"
                                                                   : "ok";
    ESP_LOGI(TAG, "clear-pending gpio=%d before=0x%08x after=0x%08x level=%d read=%s p0=0x%02x p1=0x%02x accel=%s",
             (int)WAKEKEY_GPIO, (unsigned)before, (unsigned)after, level, read_state, (unsigned)p0, (unsigned)p1,
             accel_state);
    return level;
}

esp_err_t pn_board_wakekey_arm(void) {
    esp_err_t err = configure_int_pin();
    if (err != ESP_OK) {
        return err;
    }

    // 每次重新配置前先清掉上一次的 EXT1/GPIO 唤醒，避免旧电平触发残留。/ Clear the previous arm before re-arming.
    pn_board_wakekey_disarm();

    // 先清挂起再挂载（顺序不能反）：TCA9555 的锁存中断会一直拉低 GPIO2，EXT1 ANY_LOW
    // 一旦挂上触发条件立即成立，浅睡会被 ESP_ERR_SLEEP_REJECT 拒绝或立刻醒转。
    // Clear pending before arming (order matters): a latched expander INT# holds GPIO2 low,
    // so ANY_LOW is already satisfied the moment it is armed and light sleep is rejected or
    // wakes immediately.
    const int level = pn_board_wakekey_clear_pending();
    if (level == 0) {
        // 线仍被拉低：多为按键真按住或外部器件拉低。不挂电平唤醒（会立即触发），
        // 由调用方的 500 ms 定时复核继续检测电源键。
        // Still low: usually a held key or an external driver. Do not arm a level wake
        // (it would fire at once); the caller's 500 ms timer polling still sees the key.
        s_method = WAKEKEY_METHOD_NONE;
        ESP_LOGW(TAG, "src=tca-int gpio=%d action=arm-line-low level=0 timer-only", (int)WAKEKEY_GPIO);
        return ESP_OK;
    }

    if (esp_sleep_is_valid_wakeup_gpio(WAKEKEY_GPIO)) {
        err = esp_sleep_enable_ext1_wakeup_io(WAKEKEY_GPIO_MASK, ESP_EXT1_WAKEUP_ANY_LOW);
        if (err == ESP_OK) {
            s_method = WAKEKEY_METHOD_EXT1;
            return ESP_OK;
        }
        ESP_LOGW(TAG, "src=tca-int gpio=%d method=ext1 failed=%s; trying gpio level wake", (int)WAKEKEY_GPIO,
                 esp_err_to_name(err));
    }

    // 回退：普通 GPIO 低电平唤醒（仅浅睡生效）。/ Fallback: plain GPIO low-level wake (light sleep only).
    err = gpio_wakeup_enable(WAKEKEY_GPIO, GPIO_INTR_LOW_LEVEL);
    if (err == ESP_OK) {
        err = esp_sleep_enable_gpio_wakeup();
    }
    if (err == ESP_OK) {
        s_method = WAKEKEY_METHOD_GPIO;
        return ESP_OK;
    }
    (void)gpio_wakeup_disable(WAKEKEY_GPIO);
    s_method = WAKEKEY_METHOD_NONE;
    return err;
}

void pn_board_wakekey_disarm(void) {
    // 两种方式都清一次：上一次 fallback 与本次 EXT1 之间不能留下残留触发。/ Clear both, so a fallback arm cannot leak into an EXT1 cycle.
    (void)esp_sleep_disable_ext1_wakeup_io(WAKEKEY_GPIO_MASK);
    (void)gpio_wakeup_disable(WAKEKEY_GPIO);
    s_method = WAKEKEY_METHOD_NONE;
}

const char *pn_board_wakekey_method(void) {
    switch (s_method) {
        case WAKEKEY_METHOD_EXT1:
            return "ext1";
        case WAKEKEY_METHOD_GPIO:
            return "gpio";
        default:
            return "none";
    }
}

esp_err_t pn_board_wakekey_restore_pin(void) {
    // EXT1 睡眠期间焊盘被路由到 RTC；醒来先恢复普通 GPIO 输入再读电平。
    // EXT1 routes the pad to RTC during sleep; restore the digital input before reading the level.
    return configure_int_pin();
}

bool pn_board_wakekey_int_low(void) {
    return gpio_get_level(WAKEKEY_GPIO) == 0;
}

esp_err_t pn_board_wakekey_bus_ready(void) {
    if (!shared_i2c_bus_lock(100)) {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t err = probe_tca_locked();
    shared_i2c_bus_unlock();
    if (err == ESP_OK) {
        return ESP_OK;
    }

    ESP_LOGW(TAG, "src=tca-int tca_probe=%s; resetting shared i2c", esp_err_to_name(err));
    i2c_master_bus_handle_t bus = NULL;
    if (i2c_master_get_bus_handle((i2c_port_t)READ_PICO_I2C_PORT, &bus) != ESP_OK || bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!shared_i2c_bus_lock(200)) {
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t reset = i2c_master_bus_reset(bus);
    shared_i2c_bus_unlock();
    if (reset != ESP_OK) {
        ESP_LOGW(TAG, "src=tca-int i2c_reset failed=%s", esp_err_to_name(reset));
        return reset;
    }

    if (!shared_i2c_bus_lock(100)) {
        return ESP_ERR_TIMEOUT;
    }
    err = probe_tca_locked();
    shared_i2c_bus_unlock();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "src=tca-int tca_probe_after_reset=%s", esp_err_to_name(err));
    }
    return err;
}

int pn_board_wakekey_read_port1(uint8_t *value) {
    if (value == NULL) {
        return -1;
    }
    if (tca9555_read_input(1, value) == ESP_OK) {
        return 0;
    }
    // 睡眠中若从机把 SDA 拉住，先发 9 个时钟恢复总线再读一次。/ Recover a stuck bus, then retry once.
    ESP_LOGW(TAG, "src=tca-int port1 read failed; recovering bus");
    if (pn_board_wakekey_bus_ready() != ESP_OK) {
        return -1;
    }
    return tca9555_read_input(1, value) == ESP_OK ? 0 : -1;
}

int pn_board_wakekey_power_key(void) {
    uint8_t port1 = 0;
    if (pn_board_wakekey_read_port1(&port1) != 0) {
        return -1;
    }
    return (port1 & WAKEKEY_POWER_BIT) == 0 ? 1 : 0;
}
