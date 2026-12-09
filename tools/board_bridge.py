"""board_bridge.py — 1) 在 adapter 加导出封装  2) 写 pico_nano 板级钩子"""
import os

ADAPTER = r"D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\panel\epd_board_adapter.c"
BOARD = r"D:\deepseek\pn_port\components\pn_epd_pico\pn_epd_pico_board.c"
CML = r"D:\deepseek\pn_port\components\pn_epd_pico\CMakeLists.txt"

# ---- 1) adapter 末尾加导出封装 ----
a = open(ADAPTER, encoding="utf-8").read()
if "pn_board_poweron" not in a:
    a += '''
/* ------------------------------------------------------------------ 导出
 * 供 pico_nano 的 EpdBoardDefinition 钩子复用本机已验证的电源时序。
 * 注意：ctrl_state 只在本函数内使用，置零即可（poweron 内部会重设）。
 * ------------------------------------------------------------------ */
void pn_board_poweron(void) {
    epd_ctrl_state_t st = {0};
    epd_board_poweron(&st);
}

void pn_board_poweroff(void) {
    epd_ctrl_state_t st = {0};
    epd_board_poweroff(&st);
}
'''
    open(ADAPTER, "w", encoding="utf-8").write(a)
    print("adapter wrappers added")
else:
    print("adapter wrappers exist")

# ---- 2) 板级钩子文件 ----
if not os.path.exists(BOARD):
    open(BOARD, "w", encoding="utf-8", newline="\n").write('''/*
 * pn_epd_pico_board.c — pico_nano epdiy 的本机板级定义
 *
 * 上游 epdiy 通过 EpdBoardDefinition 的 11 个钩子访问硬件。
 * 电源时序复用 pn_epd（CloudZao 已验证实现）的导出封装。
 */
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_log.h"

#include "epd_board.h"

#define TAG "pn_board"

/* 由 epd_board_adapter.c 导出 */
void pn_board_poweron(void);
void pn_board_poweroff(void);

static void board_init(uint32_t row_width) {
    ESP_LOGI(TAG, "init row_width=%u", (unsigned)row_width);
}

static void board_deinit(void) {}

static void board_set_ctrl(epd_ctrl_state_t *state, const epd_ctrl_state_t *const in) {
    (void)state;
    (void)in;
}

static void board_poweron(epd_ctrl_state_t *state) {
    (void)state;
    pn_board_poweron();
}

static void board_poweroff(epd_ctrl_state_t *state) {
    (void)state;
    pn_board_poweroff();
}

static void board_measure_vcom(epd_ctrl_state_t *state) {
    (void)state;
}

static void board_set_vcom(int vcom_mv) {
    (void)vcom_mv;
}

static float board_temperature(void) { return 21.0f; }

const EpdBoardDefinition epd_board_metalio = {
    .init = board_init,
    .deinit = board_deinit,
    .set_ctrl = board_set_ctrl,
    .poweron = board_poweron,
    .poweroff = board_poweroff,
    .measure_vcom = board_measure_vcom,
    .set_vcom = board_set_vcom,
    .get_temperature = board_temperature,
    .gpio_set_direction = NULL,
    .gpio_read = NULL,
    .gpio_write = NULL,
};
''')
    print("board hooks written")
else:
    print("board hooks exist")

# ---- 3) CMakeLists 加文件 ----
c = open(CML, encoding="utf-8").read()
if "pn_epd_pico_board.c" not in c:
    c = c.replace('set(SRCS', 'set(SRCS\n    "pn_epd_pico_board.c"', 1)
    open(CML, "w", encoding="utf-8").write(c)
    print("cmake updated")
else:
    print("cmake ok")
