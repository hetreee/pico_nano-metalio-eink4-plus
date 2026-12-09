/*
 * pn_board_init.c — 上游 read_pico_init() 的本机实现
 *
 * 按上游 8 步 bring-up：驱动初始化 → 旋转 → 像素钟 → VCOM →
 * 波形裁剪 → highlevel → 帧缓冲。
 */
#include "read_pico_init.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "read_pico_pmu.h"
#include "cst836u.h"
#include "touch_input.h"
#include "tca9555.h"
#include "tps_power.h"
#include "pn_power_hold.h"
#include "read_pico_epd_timing.h"

#include "esp_log.h"
#include "driver/gpio.h"
#include "soc/gpio_reg.h"
#include "esp_timer.h"

#include "epd_highlevel.h"
#include "epdiy.h"
#include "output_lcd/render_lcd.h"
#include "config.h"

#define TAG "pn_init"

static bool s_inited;

/* I2C 引脚级恢复已由 shared_i2c_bus.c 的 recover_i2c_bus_pins() 负责；
 * 本文件原先的未使用副本删除，保持零警告。
 * Pin-level bus recovery lives in shared_i2c_bus.c (recover_i2c_bus_pins); the unused
 * local copy was removed to keep the build warning-free. */
static bool s_touch_inited;
static EpdiyHighlevelState s_state;

bool EpdPanel_Init(void);
EpdiyHighlevelState *EpdPanel_GetHighlevelState(void);

/* 上游波形组件 */
extern void e0470_waveform_init(void);
extern const EpdWaveform E0470_WAVEFORM;

#define PN_PCLK_MHZ 20



esp_err_t pn_board_preinit(void);
static void cover_key_bind(void);
esp_err_t read_pico_init(read_pico_handle_t *hw) {
    if (!hw) return ESP_ERR_INVALID_ARG;
    *hw = (read_pico_handle_t){0};

    ESP_LOGI(TAG, "bring-up start");
    /* data 分区由 pico_nano 自行挂载，这里不介入 */
    /* OFFLINE_ORDER: 与官方一致——只释放 GPIO hold，其余交给 EpdPanel_Init */
    {
        const gpio_num_t rel[] = {4,8,9,10,11,12,13,14,15,16,17,18,19,35,37,40};
        for (unsigned i = 0; i < sizeof(rel)/sizeof(rel[0]); ++i) gpio_hold_dis(rel[i]);
        ESP_LOGW("OFFLINE_ORDER", "gpio holds released only");
    }

    if (pn_board_preinit() != ESP_OK) return ESP_FAIL;
    /* ELECCHK: 电气层检查（引脚电平 + TPS 寄存器 + TCA 端口） */
    {
        extern esp_err_t tps_read_register_ex(i2c_port_t, int, uint8_t *);
        ESP_LOGW("ELECCHK", "pins MODE(19)=%d XSTL(4)=%d XOE(18)=%d XLE(17)=%d XCL(16)=%d STV(35)=%d CKV(40)=%d",
                 gpio_get_level(19), gpio_get_level(4), gpio_get_level(18),
                 gpio_get_level(17), gpio_get_level(16), gpio_get_level(35), gpio_get_level(40));
        uint8_t a=0,b=0,c=0,d=0,e=0,f=0;
        (void)tps_read_register_ex(I2C_NUM_1, 3, &a);
        (void)tps_read_register_ex(I2C_NUM_1, 4, &b);
        (void)tps_read_register_ex(I2C_NUM_1, 6, &c);
        (void)tps_read_register_ex(I2C_NUM_1, 7, &d);
        (void)tps_read_register_ex(I2C_NUM_1, 0x0A, &e);
        (void)tps_read_register_ex(I2C_NUM_1, 0x09, &f);
        ESP_LOGW("ELECCHK", "TPS reg3=%02x reg4=%02x reg6=%02x reg7=%02x regA=%02x reg9=%02x", a,b,c,d,e,f);
        uint8_t p0=0, p1=0;
        (void)tca9555_read_input(0, &p0);
        (void)tca9555_read_input(1, &p1);
        ESP_LOGW("ELECCHK", "TCA P0=%02x P1=%02x (P1.7=%d)", p0, p1, (p1>>7)&1);
    }

    hw->hl = s_state;
    /* PMU：本机无 CW32。read_pico_pmu_init() 先探测 0x2A，探测不到就切到板级后端
     * （PCF8563 时间 / BQ27220 电量 / CX25601N 充电）。VCOM 由 TPS65185 提供，
     * 所以 pmu_ready 不因外部芯片缺失而挡住出图。
     * PMU: no CW32 on this board. read_pico_pmu_init() probes 0x2A and falls back to
     * the board back end (PCF8563 time / BQ27220 battery / CX25601N charge). VCOM still
     * comes from the TPS65185, so a missing external chip must not withhold the panel. */
    const esp_err_t pmu_start = read_pico_pmu_init(NULL, NULL);
    hw->pmu_ready = true;
    ESP_LOGI(TAG, "pmu init=%s pmu_ready=%d", esp_err_to_name(pmu_start), (int)read_pico_pmu_ready());

    /* 触摸：FT6336U（pico_nano 通过 cst836u_read 访问） */
    /* TOUCH_ON: I2C 句柄问题已修复，恢复触摸初始化 */
    s_touch_inited = touch_input_init();
    cover_key_bind();
    ESP_LOGI(TAG, "touch_input_init=%d", (int)s_touch_inited);
    hw->touch_ready = s_touch_inited;
    if (!s_touch_inited) ESP_LOGW(TAG, "touch init failed");
    hw->framebuffer = epd_hl_get_framebuffer(&hw->hl);
    return hw->framebuffer ? ESP_OK : ESP_ERR_NO_MEM;

    /* 再用 CloudZao 封装完成波形/LCD 初始化 */
    if (!EpdPanel_Init()) {
        ESP_LOGE(TAG, "panel init failed");
        return ESP_FAIL;
    }
    EpdiyHighlevelState *state = EpdPanel_GetHighlevelState();
    hw->hl = *state;
    hw->framebuffer = epd_hl_get_framebuffer(&hw->hl);
    if (!hw->framebuffer) {
        ESP_LOGE(TAG, "framebuffer unavailable");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "bring-up done");
    return ESP_OK;
}

void read_pico_deinit(read_pico_handle_t *hw) {
    if (hw) *hw = (read_pico_handle_t){0};
}

/* 在 app_main 主任务里提前初始化面板（上下文最干净） */
esp_err_t pn_board_preinit(void) {
    /* GLOBAL_DEBUG_LOG: 全局 DEBUG（实时观察系统全部动作） */
    esp_log_level_set("*", ESP_LOG_DEBUG);
    /* REALTIME_LOG: 常驻 DEBUG，便于实时抓日志定位问题 */
    esp_log_level_set("*", ESP_LOG_DEBUG);
    { extern void e0470_waveform_init(void); e0470_waveform_init();
      ESP_LOGW("PN_WAVE_INIT_OK","e0470 tables built"); }   /* P0-1 */    if (s_inited) return ESP_OK;
    /* 差分刷新跳过前导全保持相（1.2.7 leading skip）：波形表就绪后、panel/highlevel
     * 初始化前开启，与上游 read_pico_init() 的先后顺序一致。 */
    epd_set_leading_skip(true);
    ESP_LOGI(TAG, "LEADSKIP enabled");
    if (!EpdPanel_Init()) { ESP_LOGE(TAG, "preinit failed"); return ESP_FAIL; }
    /* 电源保持：TCA 起来后立刻把共享轨锁存断言到运行态（P1.3 关机脉冲=0、
     * P1.2/P1.4 共享轨=1），并按官方口径配置一次 CX25601N 电源通路。
     * 官方固件由 boards/common/power/ 层负责，本工程移植时该子树缺失。
     * Hold: assert the shared-rail TCA latch right after the expander is up and apply
     * the vendor charger power path once; the vendor's boards/common/power/ layer
     * that normally owns this was not carried over by the port. */
    (void)pn_power_hold_assert("boot");
    (void)pn_power_hold_start();
    /* 这里不再覆盖 VCOM：EpdPanel_Init() 已按 EPD_VCOM_MV（config.h，当前 2000 mV）写入；
     * 早先的 1500 mV 覆盖调用会把实验值改回去，已删除。
     * Do not override VCOM here: EpdPanel_Init() already applied EPD_VCOM_MV from config.h
     * (currently 2000 mV); the old 1500 mV override silently undid the experiment. */
    /* boot 时序下发（上游 read_pico_init.c / read_pico_board.c 的顺序）：解算 → 写进行时序/CKV/prefill。
     * LCD 外设此时已由 EpdPanel_Init() → epd_board_adapter → epd_lcd_init() 起好，
     * read_pico_epd_set_pclk() 会真的打驱动寄存器（epd_lcd_set_line_timing +
     * epd_set_lcd_pixel_clock_MHz + epd_lcd_set_prefill_lines）。
     * 开机像素钟用上游同一个式子：bus_speed × 8 / bus_width（8bit 总线上就是 20MHz）。
     * / Boot scan hand-off with upstream's own pclk formula. */
    {
        const EpdDisplay_t* display = epd_get_display();
        const int boot_pclk = display ? display->bus_speed * 8 / display->bus_width : PN_PCLK_MHZ;
        if (epd_lcd_get_display_lines() > 0) {
            read_pico_epd_set_pclk(boot_pclk);
            read_pico_epd_use_scan(READ_PICO_EPD_SCAN_FULL);
            ESP_LOGW("PN_SCAN", "boot scan FULL @%dMHz prefill=%d", read_pico_epd_pclk_mhz(),
                     epd_lcd_prefill_lines());
        } else {
            /* epd_board_init() 在 I2C 起不来时会提前返回，LCD 外设没起过；
             * 此时不能往驱动写寄存器（lcd.hal 未初始化）。 */
            ESP_LOGE("PN_SCAN", "boot scan skipped: LCD not initialized");
        }
    }
    s_state = *EpdPanel_GetHighlevelState();
    s_inited = true;
    ESP_LOGI(TAG, "preinit done");
    return ESP_OK;
}

/* PMU/时间/电量：真实实现见 read_pico_pmu.c（CW32 协议，逐函数移植）
 * 与 pn_pmu_native.c（本机 PCF8563 + BQ27220 + CX25601N 板级后端）。
 * 这里不再保留任何固定快照桩。
 * PMU/time/battery live in read_pico_pmu.c (CW32 protocol port) and
 * pn_pmu_native.c (PCF8563 + BQ27220 + CX25601N back end); no fixed snapshot stub
 * remains here. */

/* ---------------------------------------------------------------- 盖板三键
 * 本机三键是屏幕下方盖板上的三个触摸感应点，不是 GPIO：raw 中心
 * (TOUCH_VK_HOME_X / TOUCH_VK_PREV_X / TOUCH_VK_NEXT_X, TOUCH_VK_Y)，容差 TOUCH_VK_TOL。
 * FT6336U 驱动会把屏外 y 夹回显示区（touch_input.c map_to_logical），但采样回调里的
 * raw 值仍然完整，所以命中判定挂在 touch_input_set_sample_cb() 的 raw 上，
 * 与官方 lv_adapter_epdiy_touch.cc 的 HitCoverKey() 同构。
 * 命中后：1) suppress 屏内触点，同一次触摸不会再落到屏幕底边热区；
 *         2) 把 raw 点作为合成触点交回触摸流，产品层 pn_key_feed() 据此产生
 *            三键的按下/长按/抬起（长按阈值仍是 600 ms；角色键码由 pn_key 全局对调）。
 * The three cover keys are touch pads below the panel, not GPIOs: raw centers
 * (TOUCH_VK_HOME_X / TOUCH_VK_PREV_X / TOUCH_VK_NEXT_X, TOUCH_VK_Y) with TOUCH_VK_TOL.
 * The FT6336U driver clamps off-screen y back into the display, but the raw value is
 * still intact in the sample callback, so hit testing hangs off
 * touch_input_set_sample_cb() exactly like the vendor's HitCoverKey(). On a hit we
 * suppress the in-panel point (the same touch must not also land on a footer hotspot)
 * and hand the raw point back as a synthetic contact that pn_key_feed() turns into
 * press/long/release (the 600 ms long-press threshold is unchanged; pn_key applies the global role swap).
 */
#define COVERKEY_LOG_MS 500 /* 每键按下/抬起各限频 500 ms / 500 ms window per key per edge */

/* config.h 的宏名沿用官方角色名（HOME/PREV/NEXT）；这里只按物理位置取 raw 索引
 * （左=100、中=200、右=300），产品角色键码（左KEY2/中KEY1/右KEY3）由 pn_key_hit 决定。
 * config.h keeps the vendor role names; this file only maps physical positions to raw
 * indices (left=100, middle=200, right=300); pn_key_hit assigns the product roles. */
static const int s_cover_key_x[3] = {TOUCH_VK_HOME_X, TOUCH_VK_PREV_X, TOUCH_VK_NEXT_X};
static int s_cover_key = -1; /* 当前按住的键，-1 无 / held key, -1 for none */
static int s_cover_raw_x, s_cover_raw_y;
static uint64_t s_cover_log_down_at[3], s_cover_log_up_at[3];

/* raw 命中：y 在 TOUCH_VK_Y±TOL 内，且 x 落在某个键中心 ±TOL 内。
 * Raw hit test: y within TOUCH_VK_Y±TOL and x within one key center ±TOL. */
static int cover_key_hit(int raw_x, int raw_y) {
    if (raw_y < TOUCH_VK_Y - TOUCH_VK_TOL || raw_y > TOUCH_VK_Y + TOUCH_VK_TOL) return -1;
    for (int i = 0; i < 3; ++i) {
        const int dx = raw_x - s_cover_key_x[i];
        if (dx >= -TOUCH_VK_TOL && dx <= TOUCH_VK_TOL) return i;
    }
    return -1;
}

/* key=0/1/2 为物理左/中/右；产品角色依次为 KEY2/KEY1/KEY3，KEYMAP 日志的 key 同为物理键位。 */
static void cover_key_log(int raw_x, int raw_y, int key, bool suppress) {
    if (key < 0 || key >= 3) return;
    const uint64_t now_ms = (uint64_t)(esp_timer_get_time() / 1000);
    uint64_t* slot = suppress ? &s_cover_log_down_at[key] : &s_cover_log_up_at[key];
    if (*slot != 0u && now_ms >= *slot && now_ms - *slot < COVERKEY_LOG_MS) return;
    *slot = now_ms;
    ESP_LOGI(TAG, "COVERKEY: raw=(%d,%d) key=%d suppress=%d", raw_x, raw_y, key, suppress ? 1 : 0);
}

static void cover_key_begin(int key, int raw_x, int raw_y) {
    s_cover_key = key;
    s_cover_raw_x = raw_x;
    s_cover_raw_y = raw_y;
    touch_input_set_ui_suppress(true);
    touch_input_set_virtual_key(raw_x, raw_y, true);
    cover_key_log(raw_x, raw_y, key, true);
}

static void cover_key_release(bool cancelled) {
    if (s_cover_key < 0) return;
    const int key = s_cover_key;
    s_cover_key = -1;
    // 先撤合成触点：产品层随后两次空采样即判抬起（短按）或已发的长按收尾。
    // Drop the synthetic contact first: the product layer's next two empty samples
    // close the press (short) or finish the already-emitted long press.
    touch_input_set_virtual_key(0, 0, false);
    touch_input_set_ui_suppress(false);
    cover_key_log(s_cover_raw_x, s_cover_raw_y, key, false);
    if (cancelled) ESP_LOGD(TAG, "COVERKEY: cancelled key=%d raw=(%d,%d)", key, s_cover_raw_x, s_cover_raw_y);
}

static void cover_key_sample(touch_input_sample_state_t state, int raw_x, int raw_y, int lx, int ly) {
    (void)lx;
    (void)ly;
    if (state == TouchInputSamplePressed) {
        const int key = cover_key_hit(raw_x, raw_y);
        if (key < 0) {
            // 滑出三键：按抬起处理（官方 EndCoverHold(true) 同义），屏内触点恢复。
            // Slid off the keys: treat as release, same as the vendor's EndCoverHold(true).
            cover_key_release(false);
            return;
        }
        if (key == s_cover_key) {
            s_cover_raw_x = raw_x; /* 按住期间的小幅移动只更新 raw，用于日志 / refresh raw for logs */
            s_cover_raw_y = raw_y;
            return;
        }
        if (s_cover_key >= 0) cover_key_release(false); /* 滑到相邻键：先结束旧键 / ended the previous key */
        cover_key_begin(key, raw_x, raw_y);
        return;
    }
    cover_key_release(state == TouchInputSampleCancelled);
}

static void cover_key_bind(void) {
    touch_input_set_sample_cb(cover_key_sample);
}

/* ---------------------------------------------------------------- 触摸
 * pico_nano 用 cst836u_read() 取触点；本机是 FT6336U，转接一层。
 */
esp_err_t cst836u_read(cst836u_handle_t handle, cst836u_touch_t *out) {
    (void)handle;
    if (!out) return ESP_ERR_INVALID_ARG;

    if (!s_touch_inited) {
        if (!touch_input_init()) return ESP_FAIL;
        s_touch_inited = true;
        cover_key_bind();
    }

    touch_input_point_t p;
    const bool pressed = touch_input_read(&p);

    memset(out, 0, sizeof *out);
    if (!pressed) return ESP_OK;

    out->count = 1;
    out->touched = true;
    out->x = (uint16_t)p.x;
    out->y = (uint16_t)p.y;
    out->points[0].x = (uint16_t)p.x;
    out->points[0].y = (uint16_t)p.y;
    out->points[0].id = 0;
    out->points[0].event = 2;   /* 移动/按住 */
    out->points[0].active = true;
    return ESP_OK;
}

/* PMU 的按键/快照/命令实现全部搬到 read_pico_pmu.c + pn_pmu_native.c；
 * 本机的电源键是 TCA9555 P1.7（见 pn_pmu_native.c 的 key_sample）。
 * All PMU key/snapshot/command entry points moved to read_pico_pmu.c and
 * pn_pmu_native.c; the power key here is TCA9555 P1.7 (key_sample). */

/* ---- 上游 cst836u API 的本机映射（FT6336U）---- */
/* 本机触摸为 FT6336U，当前驱动不暴露寄存器写接口；睡眠优化暂不做，保持可用 */ 
esp_err_t cst836u_set_mode(cst836u_handle_t handle, cst836u_mode_t mode) {
    (void)handle;
    // FT6336U 的 G_MODE/POWER_MODE 写接口未在驱动中暴露，这里保持 no-op；
    // 记录调用点，便于确认休眠路径是否尝试过进入低功耗。
    ESP_LOGI(TAG, "TOUCHDBG: lowpower enter request mode=%d (no-op, FT6336 registers not written)", (int)mode);
    return ESP_OK;
}

esp_err_t cst836u_wake(cst836u_handle_t handle) {
    (void)handle;
    ESP_LOGI(TAG, "TOUCHDBG: lowpower exit request (no-op, FT6336 was never put to sleep)");
    return ESP_OK;
}

esp_err_t cst836u_get_info(cst836u_handle_t handle, cst836u_info_t *info) {
    (void)handle;
    if (!info) return ESP_ERR_INVALID_ARG;
    info->chip_id = 0x6336;
    info->version = 0;
    return ESP_OK;
}

/* 1.2.7 新增：唤醒键事件；实现见 pn_pmu_native.c（TCA9555 P1.7）。
 * 1.2.7 wake-key event; implemented in pn_pmu_native.c (TCA9555 P1.7). */

