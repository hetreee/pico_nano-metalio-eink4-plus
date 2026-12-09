"""
epd_timing_impl.py — 实现 read_pico_epd_timing_* 的真实逻辑

公式（来自上游头文件注释）：
  L_DL   = H / p
  H_all  = L_SL + L_BL + L_DL + L_EL
  T_line = H_all / f        (f 单位 MHz → µs)
  V_all  = F_SL + F_BL + V + F_EL
  T_frame= T_line · V_all
  T_refresh = N · T_frame    (ms)
"""
import os
import re

BASE = r"D:\deepseek\pn_port\components\pn_board_shim"
GEN = r"D:\deepseek\pn_port\tools\gen_board_api.py"

# 1) 生成器跳过这些函数（由本文件实现）
g = open(GEN, encoding="utf-8").read()
SKIP_FUNCS = [
    "read_pico_epd_scan", "read_pico_epd_refresh_ms", "read_pico_epd_set_pclk",
    "read_pico_epd_pclk_mhz", "read_pico_epd_frame_target_us",
    "read_pico_epd_set_frame_target_us", "read_pico_epd_ckv_high_max_01us",
    "read_pico_epd_set_ckv_high_max_01us", "read_pico_epd_use_scan",
    "read_pico_epd_init_lcd",
]
if "read_pico_epd_scan" not in g:
    g = g.replace('SKIP = {', 'SKIP = {\n' + "".join('    "%s",\n' % f for f in SKIP_FUNCS), 1)
    open(GEN, "w", encoding="utf-8").write(g)
    print("generator SKIP updated")

IMPL = r'''/*
 * pn_epd_timing.c — 上游扫描时序接口的本机实现
 *
 * 面板几何固定：1216×684，8-bit 总线 20 MHz，每钟 4 像素。
 * 公式见 read_pico_epd_timing.h。
 */
#include "read_pico_epd_timing.h"

#include <stdbool.h>

#define PANEL_W        1216
#define PANEL_H        684
#define PX_PER_CLK     4
#define BLANK_LINES    16          /* F_SL + F_BL + F_EL 折算 */
#define MIN_LINE_START 3            /* ≥0.3 µs @20 MHz */
#define MIN_LINE_BACK  16           /* ≥0.8 µs @20 MHz */
#define MIN_LINE_END   4

static int s_pclk_mhz = 20;
static int s_frame_target_us = 16000;
static int s_ckv_high_max = 134;
static read_pico_epd_scan_profile_t s_profile = READ_PICO_EPD_SCAN_FULL;

static int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void read_pico_epd_scan(int pclk_mhz, read_pico_epd_scan_profile_t profile,
                        read_pico_epd_scan_t *out) {
    if (!out) return;
    const int f = clamp(pclk_mhz, READ_PICO_EPD_PCLK_MIN_MHZ, READ_PICO_EPD_PCLK_MAX_MHZ);

    const int line_data = PANEL_W / PX_PER_CLK;
    const int frame_lines = PANEL_H + BLANK_LINES;

    int line_clocks = MIN_LINE_START + MIN_LINE_BACK + line_data + MIN_LINE_END;
    int line_us = (line_clocks * 1000 + f - 1) / (f * 1000);   /* 向上取整，µs */

    if (profile == READ_PICO_EPD_SCAN_FULL) {
        /* 撑到目标帧周期 */
        const int target_line_us = s_frame_target_us / frame_lines;
        if (target_line_us > line_us) {
            line_us = target_line_us;
            line_clocks = (line_us * f);
        }
    }

    const int frame_us = line_us * frame_lines;
    out->pclk_mhz = f;
    out->px_per_clk = PX_PER_CLK;
    out->line_start = MIN_LINE_START;
    out->line_back_porch = MIN_LINE_BACK;
    out->line_data = line_data;
    out->line_end = line_clocks - (MIN_LINE_START + MIN_LINE_BACK + line_data);
    out->line_clocks = line_clocks;
    out->line_us = line_us;
    out->frame_lines = frame_lines;
    out->frame_us = frame_us;
    out->frame_hz_x100 = frame_us > 0 ? (100000000 / frame_us) : 0;
    out->ckv_high_01us = s_ckv_high_max;
}

int read_pico_epd_refresh_ms(int pclk_mhz, read_pico_epd_scan_profile_t profile, int phases) {
    read_pico_epd_scan_t scan;
    read_pico_epd_scan(pclk_mhz, profile, &scan);
    const int total_us = scan.frame_us * phases;
    return (total_us + 999) / 1000;
}

void read_pico_epd_set_pclk(int pclk_mhz) {
    s_pclk_mhz = clamp(pclk_mhz, READ_PICO_EPD_PCLK_MIN_MHZ, READ_PICO_EPD_PCLK_MAX_MHZ);
}

int read_pico_epd_pclk_mhz(void) { return s_pclk_mhz; }

int read_pico_epd_frame_target_us(void) { return s_frame_target_us; }
void read_pico_epd_set_frame_target_us(int us) { if (us > 0) s_frame_target_us = us; }

int read_pico_epd_ckv_high_max_01us(void) { return s_ckv_high_max; }
void read_pico_epd_set_ckv_high_max_01us(int v) { if (v > 0) s_ckv_high_max = v; }

void read_pico_epd_use_scan(read_pico_epd_scan_profile_t profile) { s_profile = profile; }
'''

path = os.path.join(BASE, "pn_epd_timing.c")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write(IMPL)
print("wrote", path)
