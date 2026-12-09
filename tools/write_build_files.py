"""write_build_files.py — 生成 pn_port 的构建文件与 M1 main.c"""
import os
import shutil

DST = r"D:\deepseek\pn_port"
E = "{CMAKE_CURRENT_LIST_DIR}/root"

def w(rel, text):
    p = os.path.join(DST, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote", rel)

# ---- 项目 CMakeLists ----
w("CMakeLists.txt", """cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "0.1.0-M1")
add_compile_options(-Wno-missing-field-initializers)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(pn_port)
""")

# ---- sdkconfig.defaults ----
w("sdkconfig.defaults", """# E0470A14-AF / ESP32-S31 / 16 MB flash / 16 MB octal PSRAM @200 MHz
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_SPIRAM=y
CONFIG_SPIRAM_MODE_OCT=y
CONFIG_SPIRAM_SPEED_200M=y
CONFIG_SPIRAM_USE_MALLOC=y
CONFIG_SPIRAM_BOOT_INIT=y

# 板子仅引出 USB-Serial/JTAG 控制台
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
# CONFIG_ESP_CONSOLE_UART_DEFAULT is not set
# CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG is not set
CONFIG_ESP_CONSOLE_SECONDARY_NONE=y

CONFIG_LOG_DEFAULT_LEVEL_INFO=y
CONFIG_COMPILER_OPTIMIZATION_SIZE=y
CONFIG_ESPTOOLPY_FLASHMODE_DIO=y
CONFIG_ESPTOOLPY_FLASHFREQ_80M=y
CONFIG_FREERTOS_HZ=1000
""")

# ---- pn_epd 组件：直接复用已验证的 CMakeLists ----
shutil.copy2(os.path.join(r"D:\deepseek\build\m1\components\epdiy_port", "CMakeLists.txt"),
             os.path.join(DST, "components", "pn_epd", "CMakeLists.txt"))
print("copied pn_epd/CMakeLists.txt")

# ---- pn_edc 组件 ----
w("components/pn_edc/CMakeLists.txt", """# 压缩包资产：波形表 / 灰阶档位 / 残影策略 / 翻页配方 / 板级适配
idf_component_register(
    SRCS
        "wave/wave_tables.c"
        "display/edc_tier.c"
        "refresh/policy.c"
        "turn/turn_11band.c"
        "board/board_epd_adapter.c"
        "board/board_display_port.c"
    INCLUDE_DIRS
        "wave" "display" "refresh" "turn" "board"
)
""")

# ---- main 组件 ----
w("main/CMakeLists.txt", """idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES pn_epd pn_edc
)
""")

# ---- main.c（M1 行为：身份 / CRC / 清屏 / 16 级灰阶）----
w("main/main.c", r'''/*
 * pn_port M1：面板身份 + 波形自检 + 从白清屏 + 16 级灰阶
 *
 * 只做可验证的最小闭环；翻页/阅读等在 M3/M4 接入。
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "board_display_port.h"
#include "epd_display.h"
#include "epd_highlevel.h"
#include "epd_panel.h"

#define TAG "pn_port"

/* VCOM：本机实测 -1290 mV；适配层约定传幅值（M2 再改 NVS 校准） */
#define VCOM_MV 1290

#define PANEL_W 1216          /* 原生横屏宽（列） */
#define PANEL_H 684           /* 原生横屏高（行） */
#define FB_STRIDE (PANEL_W / 2)

static enum EpdDrawMode s_mode = MODE_GC16;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* 按波形名映射 epdiy 绘制模式 */
static int ops_waveform(const edc_wave_t *w) {
    if (!w) return -1;
    if (strstr(w->name, "gc16"))      s_mode = MODE_GC16;
    else if (strstr(w->name, "du"))   s_mode = MODE_DU;
    else                              s_mode = MODE_GL16;
    return 0;
}

static int ops_refresh(int x0, int y0, int x1, int y1) {
    EpdiyHighlevelState *hl = EpdPanel_GetHighlevelState();
    if (!hl) return -1;
    const EpdRect r = { .x = x0, .y = y0, .width = x1 - x0, .height = y1 - y0 };
    return epd_hl_update_area(hl, s_mode, 25, r) == EPD_DRAW_SUCCESS ? 0 : -1;
}

static int ops_power_on(void)  { epd_poweron();  return EpdPanel_IsReady() ? 0 : -1; }
static int ops_power_off(void) { epd_poweroff(); return 0; }

/*
 * 16 级灰阶：沿原生 Y 轴分档（竖屏下呈竖条）。
 * 实测物理 Y 在竖屏下自右向左增长，故翻转 Y 使最亮档位于左侧。
 */
static void draw_ramp16(uint8_t *fb) {
    for (int y = 0; y < PANEL_H; y++) {
        uint8_t *row = fb + (size_t)y * FB_STRIDE;
        unsigned level = (unsigned)(((PANEL_H - 1 - y) * 16) / PANEL_H);
        const unsigned px = level > 15 ? 15 : level;
        for (int x = 0; x < PANEL_W; x++) {
            /* epdiy 约定：偶像素 = 低半字节 */
            if (x & 1) row[x >> 1] = (uint8_t)((row[x >> 1] & 0x0Fu) | (uint8_t)(px << 4));
            else       row[x >> 1] = (uint8_t)((row[x >> 1] & 0xF0u) | (uint8_t)px);
        }
    }
}

void app_main(void) {
    vTaskDelay(pdMS_TO_TICKS(2000));   /* 留出串口抓取窗口 */

    ESP_LOGI(TAG, "M1 build: %s %dPin VCOM=-%dmV", "E0470A14-AF", 34, VCOM_MV);

    char err[128] = {0};
    const int bad = edc_wave_verify_all(err, sizeof err);
    ESP_LOGI(TAG, "waveform crc: bad=%d %s", bad, bad ? err : "all ok");

    if (!EpdPanel_Init()) {
        ESP_LOGE(TAG, "panel init failed");
        for (;;) vTaskDelay(pdMS_TO_TICKS(10000));
    }
    epd_set_vcom(VCOM_MV);
    epd_lcd_prime_white_border(true);
    ESP_LOGI(TAG, "panel ready native=%dx%d", epd_width(), epd_height());

    static const edc_port_ops_t ops = {
        .waveform_select = ops_waveform,
        .refresh_area    = ops_refresh,
        .power_on        = ops_power_on,
        .power_off       = ops_power_off,
    };
    static const edc_port_cfg_t cfg = {
        .mode = EDC_MODE_HD,
        .partials_per_full = 24,
        .wave_full    = "gc16",
        .wave_partial = "wave38",
        .wave_fast    = "du",
        .wave_turn    = "wave38",
    };
    static edc_port_t port;
    const int rc = edc_port_init(&port, &ops, PANEL_W, PANEL_H, FB_STRIDE, &cfg);
    ESP_LOGI(TAG, "edc_port_init rc=%d", rc);

    EpdiyHighlevelState *hl = EpdPanel_GetHighlevelState();
    uint8_t *fb = epd_hl_get_framebuffer(hl);

    /* 1) 从白全刷清残影 */
    epd_poweron();
    uint32_t t0 = now_ms();
    const enum EpdDrawError e0 = epd_hl_update_screen_from_white(hl, MODE_GC16, 25);
    const uint32_t t_clean = now_ms() - t0;
    epd_poweroff();
    ESP_LOGI(TAG, "from_white err=%d %ums", (int)e0, (unsigned)t_clean);

    /* 2) 16 级灰阶 */
    draw_ramp16(fb);
    epd_poweron();
    t0 = now_ms();
    const enum EpdDrawError e1 = epd_hl_update_screen(hl, MODE_GC16, 25);
    const uint32_t t_ramp = now_ms() - t0;
    epd_poweroff();
    ESP_LOGI(TAG, "ramp16 err=%d %ums", (int)e1, (unsigned)t_ramp);

    for (;;) {
        ESP_LOGI(TAG, "alive heap=%u", (unsigned)esp_get_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
''')

print("done")
