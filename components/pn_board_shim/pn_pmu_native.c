/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_pmu_native.c — 本机（Metalio E-INK 4 Plus）电源/时间后端。
 *
 * 中文：本机没有 CW32 PMU。时间取 PCF8563（0x51），电量取 BQ27220（0x55，
 * 0x08 电压 / 0x0C 电流 / 0x2C 电量百分比），充电状态取 CX25601N（0x6B）。
 * 所有 I2C 走 shared_i2c_bus_*，与面板/触摸/IO 扩展器共用一把总线锁。
 * 显示电量优先用电量计的 StateOfCharge()：那是库仑计结果，充电时不会像电压
 * 曲线那样被充电器钳在 4.35 V 而停在 95%。只有读失败/越界才退回移植自官方
 * bq27220_gauge.cc（MIT，见 kiikoread 的 C 移植）的电压曲线与滑动滤波。
 * 充电器在位以 CX25601N STATUS1 的 bit4（0x10）判定：实测环回放里插着 USB 是
 * 0x10、拔掉是 0x00。在位就显示充电——满电 100%、电流≈0 也保持，因为满电转截止
 * 不是拔线；不在位（bit4=0）判为未充电。状态位读失败时才用电池电流方向兜底，
 * 连续 2 次 > 50 mA 可以压过异常状态位强制判为充电。
 * 连续多次读失败后清除标志，绝不永久保留旧结论。全程不写电量计或充电芯片的寄存器。
 *
 * English: this board has no CW32 PMU. Time comes from the PCF8563 at 0x51,
 * battery from the BQ27220 at 0x55 (0x08 voltage, 0x0C current, 0x2C state of
 * charge) and charge state from the CX25601N at 0x6B. Every transfer goes through
 * shared_i2c_bus_* so the panel, touch controller and IO expander share one bus
 * lock. The displayed percentage prefers the gauge's coulomb-counted
 * StateOfCharge(), which does not saturate at 95% when the charger clamps the pack
 * at 4.35 V, and only falls back to the vendor bq27220_gauge.cc (MIT) voltage
 * curve with its moving average when that read fails or is out of range. The
 * charger is present when CX25601N STATUS1 bit4 (0x10) is set: the ring replay
 * shows 0x10 with the cable in and 0x00 with it out. Present means charging for the
 * display, even at 100% with ~0 mA, because termination is not an unplug; bit4=0 is
 * reported as not charging. When the status byte cannot be read the battery current
 * decides, and two consecutive samples above 50 mA override an abnormal status bit
 * and force charging. Repeated failures clear the flag instead of keeping a stale
 * conclusion. No gauge or charger register is ever written.
 */
#include "pn_pmu_native.h"

#include <string.h>

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "read_pico_pmu_protocol.h"
#include "shared_i2c_bus.h"
#include "tca9555.h"

#define TAG "PMUDBG"

#define NATIVE_PORT I2C_NUM_1 /* 工程内唯一 I2C 总线 / the project's only I2C bus */
#define BUS_LOCK_TIMEOUT_MS 1000
#define I2C_TIMEOUT_MS 200 /* BQ27220 会拉伸时钟 / the gauge stretches the clock */

/* ---------------- PCF8563（RTC） ---------------- */
#define RTC_REG_CTRL1 0x00u
#define RTC_REG_SECONDS 0x02u
#define RTC_BIT_STOP 0x20u /* CTRL1.STOP：1=停振 / stop the oscillator */
#define RTC_BIT_VL 0x80u   /* SECONDS bit7：电压丢失标志 / voltage-low flag */

/* ---------------- BQ27220（电量计） ---------------- */
#define GAUGE_REG_VOLTAGE 0x08u
#define GAUGE_REG_CURRENT 0x0Cu
/* StateOfCharge()：0x2C/0x2D，u16 小端，0..100 %，SEALED 状态可读（手册
 * SLUUBD4A §2.21 "StateOfCharge(): 0x2C and 0x2D"（p.25）/ 标准命令表 Table 2-1；
 * 中文版 ZHCUAN8A §3.21 / 表 3-1）。注意通用 BQ27xxx 的 0x1C/0x1E 在 BQ27220 上是
 * StandbyTimeToEmpty()/MaxLoadCurrent()，而 0x0C/0x0D 是 Current()，都不能当电量；
 * RemainingCapacity() 在 0x10/0x11，FullChargeCapacity() 在 0x12/0x13。
 * StateOfCharge(): 0x2C/0x2D, u16 little-endian, 0..100 %, readable while SEALED
 * (TRM SLUUBD4A §2.21 (p.25), standard command table Table 2-1; Chinese edition
 * ZHCUAN8A §3.21/Table 3-1). The generic BQ27xxx 0x1C/0x1E are
 * StandbyTimeToEmpty()/MaxLoadCurrent() on the BQ27220 and 0x0C/0x0D are
 * Current(), so none of them is the SOC; RemainingCapacity() is at 0x10/0x11 and
 * FullChargeCapacity() at 0x12/0x13. */
#define GAUGE_REG_SOC 0x2Cu
#define GAUGE_SOC_MAX 100u
#define GAUGE_MV_MIN 2500u
#define GAUGE_MV_MAX 5000u
#define CHARGE_CURRENT_DEADBAND_MA 5

/* 充电状态读失败：连续 3 次无任何充电证据，或 4 s 没有证据，就按未充电处理。
 * 4 s 覆盖 5 s 的页面轮询，拔线后第一次失败采样即可清除，不会让旧结论一直留着。
 * Charging read faults: after 3 consecutive samples without any charge evidence,
 * or 4 s without evidence, report "not charging". The 4 s window covers the 5 s
 * page poll so the flag clears on the first failed sample after the cable is
 * pulled instead of keeping a stale conclusion forever. */
#define CHARGE_FAIL_CLEAR_COUNT 3u
#define CHARGE_STALE_TIMEOUT_US (4 * 1000 * 1000LL)

/* 电流兜底：status 读失败时按电流方向判；另外连续 CHARGE_FORCE_COUNT 次 > 50 mA
 * 的真实充电电流可以压过异常状态位（例如 bit4 卡 0）强制判为充电。
 * Current fallback: without a status byte the current direction decides, and two
 * consecutive samples above 50 mA override an abnormal status bit (e.g. bit4 stuck
 * at zero) and force "charging". */
#define CHARGE_FORCE_CURRENT_MA 50
#define CHARGE_FORCE_COUNT 2u

/* ---------------- CX25601N（充电器） ---------------- */
#define CHARGER_REG_STATUS1 0x1Eu /* bits4:3=CHRG_STAT / charge phase */
/* bit4：充电器在位（VBUS present）。实测（PMU 环形缓冲回放）：插着 USB 是 0x10，
 * 拔掉是 0x00；满电转截止时 CHRG_STAT（bits4:3）也会读到 0，不能拿它当“不在位”。
 * bit4 is VBUS-present. Measured from the PMU ring replay: 0x10 plugged, 0x00
 * unplugged. CHRG_STAT (bits4:3) also reads 0 after full-charge termination, so it
 * cannot be used as the presence flag. */
#define CHARGER_STATUS_PRESENT 0x10u

/* ---------------- 官方电量曲线（bq27220_gauge.cc，MIT） ---------------- */
#define BATTERY_EMPTY_MV 3300u
#define BATTERY_FULL_CONFIRM_MV 4300u
#define BATTERY_FULL_EXIT_MV 4280u
#define SOC_FILTER_SIZE 60u
#define SOC_STEP_PERCENT 5
#define SOC_STEP_INTERVAL_US (30 * 1000 * 1000LL)
#define SOC_FILTER_INTERVAL_US (1000 * 1000LL)
#define SOC_STARTUP_DELAY_US (3 * 1000 * 1000LL)
static const uint16_t s_discharge_mv[11] = { 3300, 3481, 3565, 3624, 3663, 3702, 3757, 3828, 3919, 4021, 4211 };

/* 屏幕电量滤波：60 点滑动平均 + 30 s 单向步进（官方行为）。
 * Display SOC filter: 60-sample moving average with a 30 s one-way step. */
typedef struct {
    float samples[SOC_FILTER_SIZE];
    float sum;
    unsigned next;
    bool primed;
    int displayed; /* <0 = 尚未确定 / not decided yet */
    int64_t ready_at;
    int64_t last_step;
    int64_t last_filter;
    int64_t last_sample;
    int64_t full_since;
    int last_direction;
    bool full_confirmed;
} soc_filter_t;

typedef struct {
    bool ready;
    bool rtc_ok;
    bool gauge_ok;
    bool charger_ok;
    uint16_t mv;
    int16_t current_ma;
    bool voltage_ok;
    bool current_ok;
    bool charging;
    uint8_t charge_state;
    uint8_t charge_fail_streak; /* 连续无充电证据的采样数 / samples without charge evidence */
    int64_t charge_evidence_us; /* 最近一次读到充电证据的时刻 / last sample with charge evidence */
    uint8_t charge_rising_count; /* 连续 > CHARGE_FORCE_CURRENT_MA 的采样数 / consecutive clearly-charging samples */
    int64_t last_sample_us;
    bool key_held;
    bool key_candidate;
    int64_t key_candidate_ms;
    int64_t key_sample_ms;
    bool short_pending;
    bool wake_pending;
    /* 电源键按住满 8 s 的一次性关机请求：上游 CW32 到点自己断 EN，本机只置请求，
     * 由产品层执行“反色闪屏 + TCA9555 P1.3 脉冲”。
     * One-shot power-cut request at the 8 s hold: upstream's CW32 cuts EN itself at the
     * threshold, while this board only raises the request and lets the product layer run
     * the inverted flash plus the TCA9555 P1.3 pulse. */
    int64_t key_press_ms;   /* 本轮去抖后按下的起点；0 表示未按 / debounced press start, 0 when idle */
    bool cut_done;          /* 本轮已记录满 8 s，松开不重复 / threshold already handled this press */
    bool power_cut_pending; /* 等待产品层执行的一次性命令 / one-shot command for the product layer */
} native_hw_t;

static pmu_snapshot_t s_snap;
static native_hw_t s_hw;
static soc_filter_t s_soc;

/* ============================ 诊断环形缓冲 ============================ */
/* 拔掉 USB 后 USB-Serial-JTAG 的写路径直接返回 EIO（usb_serial_jtag_vfs.c 的
 * usb_serial_jtag_write 先查连接），PMUDBG 行被丢弃，但采样任务照常运行。这里把
 * 每次采样留在 RAM；等 USB 重新插上（未充电/未知 → 充电）时按时间顺序回放最近
 * 90 条，用来观察拔线瞬间的电流和状态位，而不依赖当时并不存在的串口。
 * Pulling the USB cable makes the USB-Serial-JTAG write path return EIO immediately
 * (usb_serial_jtag_vfs.c checks the connection first), so PMUDBG lines are dropped
 * while sampling keeps running. This RAM ring keeps one record per sample and, when
 * the cable comes back (not-charging/unknown -> charging), replays the latest 90
 * records oldest-first so the unplug instant can be inspected without a console. */

#define PMU_RING_CAPACITY 120u     /* 120 × 16 B = 1920 B / 120 records x 16 B */
#define PMU_RING_REPLAY_COUNT 90u  /* 回放/手动导出条数 / records replayed on plug-in */

typedef struct {
    uint32_t uptime_ms;
    uint16_t mv;
    int16_t current_ma;
    uint8_t status;       /* CX25601N STATUS1 原值 / raw CX25601N STATUS1 */
    uint8_t charge_state; /* PMU_CHARGE_* */
    uint8_t charging;
    uint8_t flags; /* s_snap.qb_flags */
    uint8_t pad;
} pmu_ring_record_t;

/* 必须保持 16 B，容量才按条数估算。/ Keep the record at 16 B so capacity is bounded. */
_Static_assert(sizeof(pmu_ring_record_t) == 16, "pmu_ring_record_t must stay 16 bytes");

static pmu_ring_record_t s_pmu_ring[PMU_RING_CAPACITY];
static uint16_t s_pmu_ring_head;  /* 下一条写入位置 / next write slot */
static uint16_t s_pmu_ring_count; /* 有效记录数，饱和到容量 / valid records, saturates */

static void pmu_ring_reset(void) {
    s_pmu_ring_head = 0;
    s_pmu_ring_count = 0;
}

/* 覆盖最旧一条：写满后 head 追上最旧记录。/ Overwrite the oldest record once full. */
static void pmu_ring_push(
    uint32_t uptime_ms, uint16_t mv, int16_t current_ma, uint8_t status, uint8_t charge_state, uint8_t charging,
    uint8_t flags
) {
    pmu_ring_record_t* rec = &s_pmu_ring[s_pmu_ring_head];
    rec->uptime_ms = uptime_ms;
    rec->mv = mv;
    rec->current_ma = current_ma;
    rec->status = status;
    rec->charge_state = charge_state;
    rec->charging = charging;
    rec->flags = flags;
    rec->pad = 0;
    s_pmu_ring_head = (uint16_t)((s_pmu_ring_head + 1u) % PMU_RING_CAPACITY);
    if (s_pmu_ring_count < PMU_RING_CAPACITY) ++s_pmu_ring_count;
}

/* 按时间顺序回放最近 max_records 条（0 = 全部），打印后清空。缓冲空时只打一行，
 * 避免手动触发时误以为串口没输出。
 * Replay the newest max_records records oldest-first (0 = all) and clear afterwards.
 * An empty ring logs one line so a manual dump is never silent. */
static void pmu_ring_replay(unsigned max_records) {
    const unsigned total = s_pmu_ring_count;
    if (total == 0u) {
        ESP_LOGI(TAG, "PMURING empty");
        return;
    }
    unsigned count = total;
    if (max_records != 0u && count > max_records) count = max_records;
    const unsigned first = (unsigned)(s_pmu_ring_head + PMU_RING_CAPACITY - count) % PMU_RING_CAPACITY;
    ESP_LOGI(TAG, "PMURING replay n=%u of=%u", count, total);
    for (unsigned i = 0; i < count; ++i) {
        const pmu_ring_record_t* rec = &s_pmu_ring[(first + i) % PMU_RING_CAPACITY];
        ESP_LOGI(
            TAG, "PMURING[%u] t=%lu ms mv=%u current=%d mA status=0x%02x charge=%s charging=%u flags=0x%02x", i,
            (unsigned long)rec->uptime_ms, (unsigned)rec->mv, (int)rec->current_ma, (unsigned)rec->status,
            pmu_charge_name(rec->charge_state), (unsigned)rec->charging, (unsigned)rec->flags
        );
    }
    pmu_ring_reset();
}

/* ============================ I2C 总线封装 ============================ */
/* 所有访问都必须持共享总线锁；失败的锁立即返回超时，不排队阻塞面板扫描。 */

static esp_err_t bus_probe(uint8_t addr) {
    if (!shared_i2c_bus_lock(BUS_LOCK_TIMEOUT_MS)) return ESP_ERR_TIMEOUT;
    const esp_err_t err = shared_i2c_bus_probe_locked(NATIVE_PORT, addr, 50);
    shared_i2c_bus_unlock();
    return err;
}

static esp_err_t bus_read_regs(uint8_t addr, uint8_t reg, uint8_t* buf, size_t len) {
    if (buf == NULL || len == 0) return ESP_ERR_INVALID_ARG;
    if (!shared_i2c_bus_lock(BUS_LOCK_TIMEOUT_MS)) return ESP_ERR_TIMEOUT;
    const esp_err_t err =
        shared_i2c_bus_transmit_receive_locked(NATIVE_PORT, addr, &reg, 1, buf, len, I2C_TIMEOUT_MS);
    shared_i2c_bus_unlock();
    return err;
}

static esp_err_t bus_write_regs(uint8_t addr, uint8_t reg, const uint8_t* buf, size_t len) {
    if (buf == NULL || len == 0) return ESP_ERR_INVALID_ARG;
    if (!shared_i2c_bus_lock(BUS_LOCK_TIMEOUT_MS)) return ESP_ERR_TIMEOUT;
    const esp_err_t err = shared_i2c_bus_write_reg_locked(NATIVE_PORT, addr, reg, buf, len, I2C_TIMEOUT_MS);
    shared_i2c_bus_unlock();
    return err;
}

/* ============================ 公历/UTC 换算 ============================ */
/* 不依赖 timegm/时区：RTC 只有年月日时分秒，换算必须确定。
 * Independent of timegm and the time zone: the RTC only holds calendar fields. */

static int64_t days_from_civil(int year, unsigned month, unsigned day) {
    year -= month <= 2 ? 1 : 0;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = (unsigned)(year - era * 400);
    const unsigned doy = (153u * (month + (month > 2 ? -3u : 9u)) + 2u) / 5u + day - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t days, int* year, unsigned* month, unsigned* day) {
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const unsigned mp = (5u * doy + 2u) / 153u;
    const unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
    const int m = (int)mp + (mp < 10u ? 3 : -9);
    *year = (int)(era * 400 + (int64_t)yoe) + (m <= 2 ? 1 : 0);
    *month = (unsigned)m;
    *day = d;
}

/* ============================ PCF8563 ============================ */

static uint8_t bcd_to_bin(uint8_t v) { return (uint8_t)(((v >> 4) * 10u) + (v & 0x0Fu)); }
static uint8_t bin_to_bcd(uint8_t v) { return (uint8_t)(((v / 10u) << 4) | (v % 10u)); }
static bool bcd_digits_ok(uint8_t v) { return (v & 0x0Fu) <= 9u && (v >> 4) <= 9u; }

static void rtc_log(bool vl) {
    const uint32_t unix_sec = s_snap.unix_sec;
    const int64_t days = (int64_t)unix_sec / 86400;
    const unsigned sod = (unsigned)(unix_sec % 86400u);
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    civil_from_days(days, &year, &month, &day);
    ESP_LOGI(
        TAG, "TIME_GET unix=%lu (%04d-%02u-%02u %02u:%02u:%02u) synced=%u vl=%d", (unsigned long)unix_sec, year, month,
        day, sod / 3600u, (sod / 60u) % 60u, sod % 60u, (unsigned)s_snap.time_synced, (int)vl
    );
}

/* 读 RTC；VL 或日历非法时清 time_ok，绝不把 2000-01-01 当成已校时。
 * Read the RTC; clear time_ok on VL or an impossible calendar so 2000-01-01 never passes as synced. */
static esp_err_t rtc_read(void) {
    uint8_t raw[9] = { 0 };
    s_snap.time_ok = false;
    s_snap.time_synced = 0;
    const esp_err_t err = bus_read_regs(PN_PMU_NATIVE_RTC_ADDR, RTC_REG_CTRL1, raw, sizeof(raw));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "RTC read failed: %s", esp_err_to_name(err));
        return err;
    }
    const bool vl = (raw[RTC_REG_SECONDS] & RTC_BIT_VL) != 0;
    const uint8_t sec_raw = (uint8_t)(raw[2] & 0x7Fu);
    const uint8_t min_raw = (uint8_t)(raw[3] & 0x7Fu);
    const uint8_t hour_raw = (uint8_t)(raw[4] & 0x3Fu);
    const uint8_t mday_raw = (uint8_t)(raw[5] & 0x3Fu);
    const uint8_t mon_raw = (uint8_t)(raw[7] & 0x1Fu);
    const uint8_t year_raw = raw[8];
    if (!bcd_digits_ok(sec_raw) || !bcd_digits_ok(min_raw) || !bcd_digits_ok(hour_raw) || !bcd_digits_ok(mday_raw) ||
        !bcd_digits_ok(mon_raw) || !bcd_digits_ok(year_raw)) {
        ESP_LOGW(TAG, "RTC BCD invalid: %02x %02x %02x %02x %02x %02x", sec_raw, min_raw, hour_raw, mday_raw, mon_raw,
                 year_raw);
        return ESP_ERR_INVALID_RESPONSE;
    }
    const unsigned sec = bcd_to_bin(sec_raw);
    const unsigned minute = bcd_to_bin(min_raw);
    const unsigned hour = bcd_to_bin(hour_raw);
    const unsigned mday = bcd_to_bin(mday_raw);
    const unsigned month = bcd_to_bin(mon_raw);
    const unsigned year = 2000u + bcd_to_bin(year_raw);
    if (sec > 59u || minute > 59u || hour > 23u || mday < 1u || mday > 31u || month < 1u || month > 12u) {
        ESP_LOGW(TAG, "RTC calendar invalid: %04u-%02u-%02u %02u:%02u:%02u", year, month, mday, hour, minute, sec);
        return ESP_ERR_INVALID_RESPONSE;
    }
    const int64_t days = days_from_civil((int)year, month, mday);
    const int64_t unix_sec = days * 86400 + (int64_t)hour * 3600 + (int64_t)minute * 60 + (int64_t)sec;
    if (unix_sec < 946684800LL || unix_sec > 4102444799LL) { /* 2000-01-01 .. 2100-01-01 */
        ESP_LOGW(TAG, "RTC out of range: %lld vl=%d", (long long)unix_sec, (int)vl);
        return ESP_ERR_INVALID_STATE;
    }
    s_snap.unix_sec = (uint32_t)unix_sec;
    s_snap.time_ok = true;
    /* 只按“日历可信”判同步：VL 只记录不否决，因为写时停振后恢复振荡器可能重新置位，
     * 那会把一次成功对时误判成未校准。2000-01-01 之类出厂值由日期下限挡住。
     * Sync is decided by a plausible calendar only: VL is logged, not enforced, because
     * restarting the oscillator after a write can re-set it and would reject a good write.
     * Factory defaults such as 2000-01-01 fall below the lower bound anyway. */
    s_snap.time_synced = unix_sec >= 1704067200LL ? 1u : 0u; /* 2024-01-01 */
    rtc_log(vl);
    return ESP_OK;
}

/* 写 RTC：写期间停振，成功后立刻读回校验；失败也恢复振荡器。
 * Write the RTC with the oscillator paused, read back for verification and always restart it. */
static esp_err_t rtc_write(uint32_t unix_sec) {
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    const int64_t days = (int64_t)unix_sec / 86400;
    const unsigned sod = (unsigned)((uint32_t)(unix_sec % 86400u));
    civil_from_days(days, &year, &month, &day);
    if (year < 2000 || year > 2099) return ESP_ERR_INVALID_ARG;

    uint8_t ctrl = 0;
    esp_err_t err = bus_read_regs(PN_PMU_NATIVE_RTC_ADDR, RTC_REG_CTRL1, &ctrl, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "RTC CTRL1 read failed: %s", esp_err_to_name(err));
        return err;
    }
    uint8_t stopped = (uint8_t)(ctrl | RTC_BIT_STOP);
    err = bus_write_regs(PN_PMU_NATIVE_RTC_ADDR, RTC_REG_CTRL1, &stopped, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "RTC stop failed: %s", esp_err_to_name(err));
        return err;
    }
    const uint8_t regs[7] = {
        bin_to_bcd((uint8_t)sod % 60u),
        bin_to_bcd((uint8_t)((sod / 60u) % 60u)),
        bin_to_bcd((uint8_t)(sod / 3600u)),
        bin_to_bcd((uint8_t)day),
        bin_to_bcd((uint8_t)((days + 4) % 7)), /* 1970-01-01 是星期四，tm_wday 以周日为 0 */
        bin_to_bcd((uint8_t)month),
        bin_to_bcd((uint8_t)(year - 2000)),
    };
    const esp_err_t written = bus_write_regs(PN_PMU_NATIVE_RTC_ADDR, RTC_REG_SECONDS, regs, sizeof(regs));
    uint8_t running = (uint8_t)(ctrl & (uint8_t)~RTC_BIT_STOP);
    const esp_err_t resumed = bus_write_regs(PN_PMU_NATIVE_RTC_ADDR, RTC_REG_CTRL1, &running, 1);
    esp_err_t result = written != ESP_OK ? written : resumed;
    if (result == ESP_OK) result = rtc_read();
    ESP_LOGI(
        TAG, "TIME_SYNC utc=%lu write=%s oscillator=%s readback=%lu st=%s", (unsigned long)unix_sec,
        esp_err_to_name(written), resumed == ESP_OK ? "running" : "unknown", (unsigned long)s_snap.unix_sec,
        esp_err_to_name(result)
    );
    return result;
}

/* ============================ 电量/充电 ============================ */

static float voltage_to_percent(uint16_t mv, bool charging) {
    if (mv <= BATTERY_EMPTY_MV) return 0.0f;
    if (charging) {
        if (mv >= BATTERY_FULL_CONFIRM_MV) return 100.0f;
        return (float)(mv - BATTERY_EMPTY_MV) * 100.0f / (float)(BATTERY_FULL_CONFIRM_MV - BATTERY_EMPTY_MV);
    }
    for (unsigned i = 1; i < 11u; ++i) {
        if (mv <= s_discharge_mv[i]) {
            return (float)(i - 1u) * 10.0f +
                   (float)(mv - s_discharge_mv[i - 1u]) * 10.0f / (float)(s_discharge_mv[i] - s_discharge_mv[i - 1u]);
        }
    }
    return 100.0f;
}

/* 读 BQ27220 StateOfCharge()：0x2C/0x2D，u16 小端，合法 0..100 %。
 * 返回 -1 表示读失败或越界，调用方退回电压曲线。
 * Read BQ27220 StateOfCharge() at 0x2C/0x2D (u16 LE, 0..100 %). Returns -1 on a
 * read fault or an out-of-range value so the caller falls back to the voltage curve. */
static int gauge_read_soc(void) {
    uint8_t raw[2] = { 0, 0 };
    if (bus_read_regs(PN_PMU_NATIVE_GAUGE_ADDR, GAUGE_REG_SOC, raw, sizeof(raw)) != ESP_OK) return -1;
    const unsigned soc = (unsigned)raw[0] | ((unsigned)raw[1] << 8);
    if (soc > GAUGE_SOC_MAX) return -1;
    return (int)soc;
}

/* 电量来源只在变化时打印（采样 1 s 一次，避免刷屏）。
 * Log the SOC source only when the source or the published value changes; the
 * sampler runs once per second, so unconditional logging would flood the console. */
static void soc_log(bool from_gauge, int level) {
    static int last_level = -1;
    static int last_source = -1;
    const int source = from_gauge ? 1 : 0;
    if (source == last_source && level == last_level) return;
    last_source = source;
    last_level = level;
    ESP_LOGI(TAG, "soc src=%s value=%d%%", from_gauge ? "gauge" : "voltage", level);
}

static void soc_filter_reset(int64_t now) {
    memset(&s_soc, 0, sizeof(s_soc));
    s_soc.displayed = -1;
    s_soc.ready_at = now + SOC_STARTUP_DELAY_US;
}

/* 返回 false 表示本轮不发布显示电量（起动等待/采样失败/滤波未稳定）。
 * Returns false when no display SOC is published this round. */
static bool soc_filter_update(bool valid, uint16_t mv, int16_t current_ma, int64_t now, int* level, bool* charging) {
    *level = 0;
    *charging = false;
    if (now < s_soc.ready_at) return false;
    if (!valid || mv < GAUGE_MV_MIN || mv > GAUGE_MV_MAX) {
        s_soc.full_since = 0;
        return false;
    }
    if (s_soc.last_sample != 0 && now - s_soc.last_sample > 2 * SOC_FILTER_INTERVAL_US) s_soc.full_since = 0;
    s_soc.last_sample = now;

    const bool raw_charging = current_ma > CHARGE_CURRENT_DEADBAND_MA;
    /* 换曲线时重新填窗口，显示值与步进计时仍保留。/ Re-prime on curve changes, keep the displayed value. */
    if (s_soc.displayed >= 0 && raw_charging != (s_soc.last_direction > 0)) s_soc.primed = false;
    if (!s_soc.primed || now - s_soc.last_filter >= SOC_FILTER_INTERVAL_US) {
        const float sample = voltage_to_percent(mv, raw_charging);
        if (!s_soc.primed) {
            for (unsigned i = 0; i < SOC_FILTER_SIZE; ++i) s_soc.samples[i] = sample;
            s_soc.sum = sample * (float)SOC_FILTER_SIZE;
            s_soc.next = 0;
            s_soc.primed = true;
        } else {
            s_soc.sum -= s_soc.samples[s_soc.next];
            s_soc.samples[s_soc.next] = sample;
            s_soc.sum += sample;
            s_soc.next = (s_soc.next + 1u) % SOC_FILTER_SIZE;
        }
        s_soc.last_filter = now;
    }
    int target = (int)(s_soc.sum / (float)SOC_FILTER_SIZE);
    if (target < 0) target = 0;
    if (target > 100) target = 100;

    if (mv >= BATTERY_FULL_CONFIRM_MV) {
        if (s_soc.full_since == 0) s_soc.full_since = now;
        if (now - s_soc.full_since >= SOC_STEP_INTERVAL_US) s_soc.full_confirmed = true;
    } else {
        s_soc.full_since = 0;
    }
    if (mv < BATTERY_FULL_EXIT_MV) s_soc.full_confirmed = false;
    if (target >= 100 && !s_soc.full_confirmed) target = 100 - SOC_STEP_PERCENT;
    if (s_soc.full_confirmed) target = 100;

    const int direction = raw_charging ? 1 : (current_ma < -CHARGE_CURRENT_DEADBAND_MA ? -1 : 0);
    if (s_soc.displayed >= 0 && direction != s_soc.last_direction) s_soc.last_step = now;
    s_soc.last_direction = direction;

    target = (target / SOC_STEP_PERCENT) * SOC_STEP_PERCENT;
    if (s_soc.displayed < 0) {
        s_soc.displayed = target;
        s_soc.last_step = now;
    } else if (now - s_soc.last_step >= SOC_STEP_INTERVAL_US) {
        const bool rising = raw_charging || s_soc.full_confirmed;
        if ((rising && target > s_soc.displayed) || (!rising && target < s_soc.displayed)) {
            s_soc.displayed += rising ? SOC_STEP_PERCENT : -SOC_STEP_PERCENT;
            s_soc.last_step = now;
        }
    }
    *level = s_soc.displayed;
    *charging = raw_charging && *level < 100;
    return true;
}

static void battery_log(void) {
    static uint16_t last_mv = 0xFFFF;
    static int last_percent = -1;
    static uint8_t last_charge = 0xFFu;
    const int percent = (s_snap.qb_flags & 0x02u) != 0 ? ((int)s_snap.qb_soc + 5) / 10 : -1;
    const bool changed = s_snap.battery_mv + 10u < last_mv || s_snap.battery_mv > last_mv + 10u ||
                         percent != last_percent || s_snap.charge_state != last_charge;
    if (!changed) return;
    last_mv = s_snap.battery_mv;
    last_percent = percent;
    last_charge = s_snap.charge_state;
    if (percent < 0) {
        ESP_LOGI(
            TAG, "battery mv=%u current=%d mA percent=hidden charge=%s flags=0x%02x", (unsigned)s_snap.battery_mv,
            (int)s_hw.current_ma, pmu_charge_name(s_snap.charge_state), (unsigned)s_snap.qb_flags
        );
    } else {
        ESP_LOGI(
            TAG, "battery mv=%u current=%d mA percent=%d%% (%u permille) charge=%s charging=%u flags=0x%02x",
            (unsigned)s_snap.battery_mv, (int)s_hw.current_ma, percent, (unsigned)s_snap.qb_soc,
            pmu_charge_name(s_snap.charge_state), (unsigned)((s_snap.flags & PMU_STATUS_CHARGING_ACTIVE) != 0),
            (unsigned)s_snap.qb_flags
        );
    }
}

/* 充电器在位/充电结论只在变化时打印：采样 1 s 一次，无条件打印会刷屏。
 * 正常路径打 "charger present=1 (status=0x10) charging=1"；状态字节读失败时
 * 打 read-fail，避免把没读到的值当成 0x00。
 * Log the presence/charging conclusion only when it changes; the sampler runs once
 * per second. The normal path prints "charger present=1 (status=0x10) charging=1";
 * a failed status read prints read-fail instead of pretending the byte was 0x00. */
static void charger_log(bool status_ok, uint8_t status, bool present, bool charging) {
    static int8_t last_present = -1;
    static int8_t last_charging = -1;
    static int8_t last_ok = -1;
    const int8_t ok = status_ok ? 1 : 0;
    const int8_t p = present ? 1 : 0;
    const int8_t c = charging ? 1 : 0;
    if (ok == last_ok && p == last_present && c == last_charging) return;
    last_ok = ok;
    last_present = p;
    last_charging = c;
    if (status_ok) {
        ESP_LOGI(TAG, "charger present=%d (status=0x%02x) charging=%d", (int)p, (unsigned)status, (int)c);
    } else {
        ESP_LOGW(TAG, "charger present=%d (status=read-fail) charging=%d", (int)p, (int)c);
    }
}

/* 采一次电量/电流/充电状态；1 s 内重复调用直接返回。
 * Sample battery/current/charge state; repeat calls within 1 s return immediately. */
static void battery_sample(void) {
    const int64_t now = esp_timer_get_time();
    if (s_hw.last_sample_us != 0 && now - s_hw.last_sample_us < SOC_FILTER_INTERVAL_US) return;
    /* 触发判定比较的是上一轮已发布的状态；本轮结束前 s_hw.charge_state 还是旧值。
     * The plug-in test compares against the previously published state, which
     * s_hw.charge_state still holds until the end of this sample. */
    const uint8_t prev_charge_state = s_hw.charge_state;
    s_hw.last_sample_us = now;

    uint8_t raw[2] = { 0, 0 };
    bool voltage_ok = bus_read_regs(PN_PMU_NATIVE_GAUGE_ADDR, GAUGE_REG_VOLTAGE, raw, sizeof(raw)) == ESP_OK;
    uint16_t mv = (uint16_t)(raw[0] | ((uint16_t)raw[1] << 8));
    if (voltage_ok && (mv < GAUGE_MV_MIN || mv > GAUGE_MV_MAX)) voltage_ok = false;

    const bool current_ok = bus_read_regs(PN_PMU_NATIVE_GAUGE_ADDR, GAUGE_REG_CURRENT, raw, sizeof(raw)) == ESP_OK;
    const int16_t current_ma =
        current_ok ? (int16_t)((uint16_t)raw[0] | ((uint16_t)raw[1] << 8)) : (int16_t)0;

    /* 电量计 SOC 优先；读失败/越界才退回电压曲线。
     * Gauge SOC first; the voltage curve is only a fallback for a failed or invalid read. */
    const int gauge_soc = gauge_read_soc();

    uint8_t status = 0;
    const bool status_ok = bus_read_regs(PN_PMU_NATIVE_CHARGER_ADDR, CHARGER_REG_STATUS1, &status, 1) == ESP_OK;
    /* STATUS1 bit4 = 充电器在位（VBUS present）。实测环回放：插着 0x10、拔掉 0x00；
     * CHRG_STAT（bits4:3）在满电转截止后也是 0，绝不能拿它当“不在位”。
     * STATUS1 bit4 is VBUS-present (0x10 plugged, 0x00 unplugged). CHRG_STAT (bits4:3)
     * also reads 0 after full-charge termination, so it must never be used as the
     * presence flag. */
    const bool present = status_ok && (status & CHARGER_STATUS_PRESENT) != 0;

    bool charging = false;
    bool known = true;
    if (present) {
        /* 在位即充电：满电 100%、电流≈0 也保持闪电图标，转截止不是拔线。
         * Present means charging for the icon even at 100% with ~0 mA: charger
         * termination is not an unplug. */
        charging = true;
    } else if (status_ok) {
        charging = false; /* bit4=0：不在位 / bit4 clear: no charger is present */
    } else if (current_ok) {
        /* 状态位读失败才按电流方向兜底：≤ 死区即未充电（拔线后电流回零或反向）。
         * Only without a status byte does the current direction decide: at or below the
         * deadband the pack is not charging (after unplug it falls to zero or reverses). */
        charging = current_ma > CHARGE_CURRENT_DEADBAND_MA;
    } else {
        known = false;
    }
    if (!known) {
        /* 没有任何充电证据：先短暂保持，连续失败或超时后清标志，绝不永久保留。
         * No charge evidence at all: hold briefly, then clear after repeated failures
         * or the stale timeout — never keep the old conclusion forever. */
        ++s_hw.charge_fail_streak;
        const bool stale =
            s_hw.charge_evidence_us == 0 || now - s_hw.charge_evidence_us >= CHARGE_STALE_TIMEOUT_US;
        if (s_hw.charge_fail_streak >= CHARGE_FAIL_CLEAR_COUNT || stale) {
            unsigned fails = s_hw.charge_fail_streak;
            if (stale) {
                const unsigned silent =
                    s_hw.charge_evidence_us == 0 ? 0u : (unsigned)((now - s_hw.charge_evidence_us) / 1000000LL);
                if (silent > fails) fails = silent;
            }
            if (s_hw.charging) ESP_LOGW(TAG, "charging cleared after %u failed reads", fails);
            charging = false;
            known = true;
            s_hw.charge_fail_streak = 0;
        } else {
            charging = s_hw.charging; /* 最多保持一次采样，不永久 / hold one sample at most, never forever */
        }
    } else {
        s_hw.charge_fail_streak = 0;
        s_hw.charge_evidence_us = now;
    }

    /* 状态位异常兜底：连续 CHARGE_FORCE_COUNT 次 > 50 mA 的真实充电电流强制判为
     * 充电（例如 bit4 卡 0）。满电在位时电流≈0，不会触发，因此不会把图标关掉。
     * Current override: CHARGE_FORCE_COUNT consecutive samples above 50 mA force
     * "charging" even if the status bit is abnormal (e.g. bit4 stuck at zero). A full
     * pack at ~0 mA never triggers it, so the icon cannot be turned off by this path. */
    if (current_ok && current_ma > CHARGE_FORCE_CURRENT_MA) {
        if (s_hw.charge_rising_count < 0xFFu) ++s_hw.charge_rising_count;
    } else {
        s_hw.charge_rising_count = 0;
    }
    if (s_hw.charge_rising_count >= CHARGE_FORCE_COUNT) charging = true;

    if (known) charger_log(status_ok, status, present, charging);

    /* 电压滤波照常维护，电量计失效时可立即接续，不必重新填 60 点窗口。
     * Gauge SOC first; the voltage filter keeps running so a gauge fault falls back
     * immediately instead of re-priming the 60-sample window. */
    int voltage_level = 0;
    bool voltage_charging = false;
    const bool voltage_valid =
        soc_filter_update(voltage_ok && current_ok, mv, current_ma, now, &voltage_level, &voltage_charging);
    int level = 0;
    bool display_charging = false;
    bool display_valid = false;
    if (gauge_soc >= 0) {
        level = gauge_soc;
        display_charging = current_ma > CHARGE_CURRENT_DEADBAND_MA && level < 100;
        display_valid = true;
        s_soc.displayed = level; /* 兜底从当前显示值继续，不从旧曲线值跳变 / the fallback continues from here */
    } else if (voltage_valid) {
        level = voltage_level;
        display_charging = voltage_charging;
        display_valid = true;
    }
    if (display_valid) soc_log(gauge_soc >= 0, level);

    s_hw.voltage_ok = voltage_ok;
    s_hw.current_ok = current_ok;
    s_hw.mv = voltage_ok ? mv : 0;
    s_hw.current_ma = current_ma;
    s_hw.charging = charging;
    /* 在位就报 CHARGING（满电 100% 也报），保证闪电图标亮；不在位报 NOT_CHARGING。
     * 只有状态和电流都读不到时才报 UNKNOWN。
     * Present always publishes CHARGING (a full pack included) so the lightning icon
     * stays lit; absent publishes NOT_CHARGING. UNKNOWN only when neither the status
     * byte nor the current is readable. */
    s_hw.charge_state = known ? (uint8_t)(charging ? PMU_CHARGE_CHARGING : PMU_CHARGE_NOT_CHARGING)
                              : (uint8_t)PMU_CHARGE_UNKNOWN;

    s_snap.battery_mv = s_hw.mv;
    s_snap.battery_raw = s_hw.mv;
    s_snap.mcu_temp_centi = 0;
    s_snap.charge_state = s_hw.charge_state;
    s_snap.qb_mv = s_hw.mv;
    s_snap.qb_charge = s_hw.charge_state;
    if (display_valid) {
        s_snap.soc_permille = (uint16_t)(level * 10);
        s_snap.qb_soc = (uint16_t)(level * 10);
    } else {
        s_snap.soc_permille = 0xFFFFu;
        s_snap.qb_soc = 0xFFFFu;
    }
    s_snap.qb_flags = (uint8_t)((voltage_ok ? 0x01u : 0x00u) | (display_valid ? 0x02u : 0x00u) |
                                (display_valid && display_charging ? 0x04u : 0x00u));
    s_snap.flags = (uint32_t)((voltage_ok ? PMU_STATUS_BATTERY_VALID : 0u) |
                              (s_hw.charging ? PMU_STATUS_CHARGING_ACTIVE : 0u) |
                              (s_hw.key_held ? PMU_STATUS_KEY_PRESSED : 0u));
    s_snap.uptime_ms = (uint32_t)(now / 1000);
    /* 先写环再打印：即使控制台写失败/卡住，本轮样本也已经留在 RAM 里。
     * Record before logging so this sample is already in RAM if the console write
     * fails or stalls. */
    pmu_ring_push(
        s_snap.uptime_ms, s_snap.battery_mv, current_ma, status, s_hw.charge_state,
        (uint8_t)(s_hw.charging ? 1u : 0u), s_snap.qb_flags
    );
    battery_log();

    /* 未充电/未知 → 充电：USB 重新插上，回放最近 90 条（含本轮）后清空。
     * not-charging/unknown -> charging: the cable came back. Replay the latest 90
     * records (this one included), oldest first, then clear. */
    if (prev_charge_state != (uint8_t)PMU_CHARGE_CHARGING &&
        s_hw.charge_state == (uint8_t)PMU_CHARGE_CHARGING) {
        pn_pmu_native_ring_dump();
    }
}

/* ============================ 电源键（TCA9555 P1.7） ============================ */

/* 按住达到 PMU_KEY_FORCE_OFF_MS 只置一次请求。松开时也复核，锁屏绘制期间即使没
 * 采到阈值，满 8 s 的按住也不会漏掉。100 ms 轮询误差只影响命中时刻，不影响判定。
 * The hold reaching PMU_KEY_FORCE_OFF_MS raises the request once. The release path
 * rechecks too, so an 8 s hold is not lost when the threshold fell inside a lock-page
 * draw. Polling jitter only moves the hit instant, never the decision. */
static void key_hold_sample(int64_t now_ms) {
    if (s_hw.key_press_ms == 0 || s_hw.cut_done) return;
    const uint32_t held =
        now_ms >= s_hw.key_press_ms ? (uint32_t)(now_ms - s_hw.key_press_ms) : 0u;
    if (held < PMU_KEY_FORCE_OFF_MS) return;
    s_hw.cut_done = true;
    s_hw.power_cut_pending = true;
}

/* 本机电源键是 TCA9555 P1.7（BOARD_IO_POWER_KEY，低有效）；25 ms 去抖。
 * 按下仍只置既有短按/唤醒位，锁屏语义不变；按住计时只服务 8 s 强制断电。
 * The power key is TCA9555 P1.7 (BOARD_IO_POWER_KEY, active low) with 25 ms debounce.
 * A press still only raises the existing short/wake flags, leaving lock semantics alone;
 * the hold timer exists solely for the 8 s forced power-off. */
static void key_sample(void) {
    const int64_t now_ms = esp_timer_get_time() / 1000;
    /* 绘制路径会多次调用 battery_percent()，20 ms 内复用上次电平，避免 I2C 抖动。
     * Rendering calls battery_percent() several times per frame; reuse the last level
     * within 20 ms so the shared bus is not hammered. */
    if (s_hw.key_sample_ms != 0 && now_ms - s_hw.key_sample_ms < 20) return;
    s_hw.key_sample_ms = now_ms;
    uint8_t port1 = 0;
    if (tca9555_read_input(1, &port1) != ESP_OK) return; /* 读失败保留上次状态 / keep the last state on a fault */
    const bool pressed = ((port1 >> 7) & 0x01u) == 0;
    if (pressed != s_hw.key_candidate) {
        s_hw.key_candidate = pressed;
        s_hw.key_candidate_ms = now_ms;
    }
    if (s_hw.key_candidate != s_hw.key_held && now_ms - s_hw.key_candidate_ms >= 25) {
        s_hw.key_held = s_hw.key_candidate;
        if (s_hw.key_held) {
            s_hw.key_press_ms = now_ms;
            s_hw.cut_done = false;
            s_hw.short_pending = true;
            s_hw.wake_pending = true;
        } else {
            key_hold_sample(now_ms); /* 松开前复核满 8 s / recheck a full 8 s hold on release */
            s_hw.key_press_ms = 0;
        }
    } else if (s_hw.key_held) {
        key_hold_sample(now_ms); /* 按住期间在阈值处命中 / hit the threshold while held */
    }
    s_snap.key_state = s_hw.key_held ? 1u : 0u;
    s_snap.flags = (s_snap.flags & (uint32_t)~PMU_STATUS_KEY_PRESSED) |
                   (uint32_t)(s_hw.key_held ? PMU_STATUS_KEY_PRESSED : 0u);
}

/* ============================ 对外接口 ============================ */

esp_err_t pn_pmu_native_init(void) {
    memset(&s_snap, 0, sizeof(s_snap));
    memset(&s_hw, 0, sizeof(s_hw));
    soc_filter_reset(esp_timer_get_time());
    pmu_ring_reset(); /* 新会话不重复回放旧记录 / never replay a previous session's records */
    s_snap.present = true;
    s_snap.identity_ok = true;
    s_snap.status_ok = true; /* 按键走本地扩展器，状态永远可读 / keys are local, status is always readable */

    i2c_master_bus_handle_t bus = NULL;
    if (i2c_master_get_bus_handle(NATIVE_PORT, &bus) != ESP_OK || bus == NULL) {
        ESP_LOGW(TAG, "shared I2C bus not ready; native PMU deferred");
        return ESP_ERR_INVALID_STATE;
    }
    (void)tca9555_init();

    s_hw.rtc_ok = bus_probe(PN_PMU_NATIVE_RTC_ADDR) == ESP_OK;
    s_hw.gauge_ok = bus_probe(PN_PMU_NATIVE_GAUGE_ADDR) == ESP_OK;
    s_hw.charger_ok = bus_probe(PN_PMU_NATIVE_CHARGER_ADDR) == ESP_OK;
    ESP_LOGI(
        TAG, "probe native: PCF8563@0x%02X=%d BQ27220@0x%02X=%d CX25601N@0x%02X=%d", PN_PMU_NATIVE_RTC_ADDR,
        (int)s_hw.rtc_ok, PN_PMU_NATIVE_GAUGE_ADDR, (int)s_hw.gauge_ok, PN_PMU_NATIVE_CHARGER_ADDR,
        (int)s_hw.charger_ok
    );

    key_sample();
    if (s_hw.rtc_ok) (void)rtc_read();
    battery_sample();
    s_hw.ready = true;
    return ESP_OK;
}

void pn_pmu_native_deinit(void) {
    memset(&s_snap, 0, sizeof(s_snap));
    memset(&s_hw, 0, sizeof(s_hw));
    memset(&s_soc, 0, sizeof(s_soc));
    pmu_ring_reset();
}

/* 公开入口：手动回放最近 90 条并清空（本轮由插线自动触发，先留接口）。
 * Public entry: replay the latest 90 records and clear (automatic trigger is the
 * cable plug-in; this hook is for future manual use). */
void pn_pmu_native_ring_dump(void) { pmu_ring_replay(PMU_RING_REPLAY_COUNT); }

bool pn_pmu_native_ready(void) { return s_hw.ready; }

const pmu_snapshot_t* pn_pmu_native_get(void) { return &s_snap; }

esp_err_t pn_pmu_native_poll(void) {
    if (!s_hw.ready) {
        const esp_err_t err = pn_pmu_native_init();
        if (err != ESP_OK) return err;
    }
    key_sample();
    battery_sample();
    if (!s_snap.time_ok && s_hw.rtc_ok) (void)rtc_read();
    return ESP_OK;
}

esp_err_t pn_pmu_native_refresh(void) {
    const esp_err_t err = pn_pmu_native_poll();
    if (s_hw.rtc_ok) (void)rtc_read();
    return err;
}

esp_err_t pn_pmu_native_cmd(uint16_t code, const uint8_t* payload, uint8_t plen) {
    if (!s_hw.ready) {
        const esp_err_t err = pn_pmu_native_init();
        if (err != ESP_OK) return err;
    }
    if (code == PMU_CMD_TIME_GET) {
        if (!s_hw.rtc_ok) return ESP_ERR_NOT_SUPPORTED;
        return rtc_read();
    }
    if (code == PMU_CMD_TIME_SYNC) {
        if (payload == NULL || plen != 4) return ESP_ERR_INVALID_ARG;
        if (!s_hw.rtc_ok) return ESP_ERR_NOT_SUPPORTED;
        const uint32_t utc = (uint32_t)payload[0] | ((uint32_t)payload[1] << 8) | ((uint32_t)payload[2] << 16) |
                             ((uint32_t)payload[3] << 24);
        return rtc_write(utc);
    }
    if (code == PMU_CMD_HOST_READY) return ESP_OK; /* 无主控握手：面板上电由 TPS65185 负责 / no host handshake needed */
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t pn_pmu_native_vcom_get(int* out_mv) {
    if (out_mv == NULL) return ESP_ERR_INVALID_ARG;
    /* 本机没有存 VCOM 标定值：返回 0 表示“未知”，由 app 侧保持 EPD_VCOM_MV。
     * VCOM 归 TPS65185 所有，由 epd_board_adapter 下发/回读，PMU 不参与。
     * No calibrated VCOM is stored on this board: 0 means "unknown" so the app keeps
     * EPD_VCOM_MV. VCOM is owned by the TPS65185 and applied by epd_board_adapter;
     * the PMU is not involved. */
    *out_mv = 0;
    return ESP_OK;
}

esp_err_t pn_pmu_native_uid_get(uint8_t out[PMU_CHIP_UID_LEN]) {
    if (out != NULL) memset(out, 0, PMU_CHIP_UID_LEN);
    return ESP_ERR_NOT_SUPPORTED;
}

void pn_pmu_native_drain_events(void) {
    /* 只清事件位，不动按住计时与强制断电请求：后者是等待产品层执行的命令。
     * Clear event flags only, never the hold timer or forced power-cut request, which is
     * a command the product layer still has to run. */
    s_hw.short_pending = false;
    s_hw.wake_pending = false;
}

bool pn_pmu_native_take_key_short(void) {
    if (!s_hw.ready) {
        if (pn_pmu_native_init() != ESP_OK) return false;
    }
    key_sample();
    if (!s_hw.short_pending) return false;
    s_hw.short_pending = false;
    return true;
}

bool pn_pmu_native_take_key_wakeup(void) {
    if (!s_hw.ready) {
        if (pn_pmu_native_init() != ESP_OK) return false;
    }
    key_sample();
    if (!s_hw.wake_pending) return false;
    s_hw.wake_pending = false;
    return true;
}

bool pn_pmu_native_take_forced_off(void) {
    if (!s_hw.ready) {
        if (pn_pmu_native_init() != ESP_OK) return false;
    }
    key_sample();
    if (!s_hw.power_cut_pending) return false;
    s_hw.power_cut_pending = false;
    return true;
}

esp_err_t pn_pmu_native_report_ready(void) {
    static bool logged;
    if (!s_hw.ready && pn_pmu_native_init() != ESP_OK) return ESP_ERR_INVALID_STATE;
    if (!logged) {
        logged = true;
        ESP_LOGI(
            TAG, "report_ready: native power path (gauge=%d charger=%d rtc=%d) power=BOARD", (int)s_hw.gauge_ok,
            (int)s_hw.charger_ok, (int)s_hw.rtc_ok
        );
    }
    return ESP_OK;
}
