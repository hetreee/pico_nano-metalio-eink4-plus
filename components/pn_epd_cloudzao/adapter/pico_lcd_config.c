/*
 * pico_lcd_config.c — pico_nano 时序解算结果 → CloudZao LcdEpdConfig_t 的字段转换（B6）
 *
 * 依据：
 *  - pico_nano 侧: pn_board_shim/pn_epd_timing.c:175-189（read_pico_epd_init_lcd 的 .line 扁平化写法）
 *  - CloudZao 侧: output_lcd/lcd_driver.h:36-46（字段平铺，无 LcdLineTiming_t）
 *  - P4 已为 CloudZao 增加 line_end 字段（L_EL）
 *
 * 只用标量入参，避免适配层反向依赖 pn_board_shim 的头文件。
 */
#include <string.h>
#include "output_lcd/lcd_driver.h"

void pico_adapter_fill_lcd_config(
    LcdEpdConfig_t* cfg,
    int pclk_mhz,          /* read_pico_epd_scan_t.pclk_mhz          */
    int le_high_time,      /* read_pico_epd_scan_t.line_start        */
    int line_front_porch,  /* read_pico_epd_scan_t.line_back_porch   */
    int line_end,          /* read_pico_epd_scan_t.line_end (L_EL)   */
    int ckv_high_01us,     /* read_pico_epd_scan_t.ckv_high_01us     */
    int bus_width,         /* 8 for this panel                       */
    int dummy_clocks_after_data
) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->pixel_clock          = (size_t)pclk_mhz * 1000u * 1000u;
    cfg->le_high_time         = le_high_time;
    cfg->line_front_porch     = line_front_porch;
    cfg->line_end             = line_end;
    cfg->ckv_high_time        = ckv_high_01us;
    cfg->bus_width            = bus_width;
    cfg->dummy_clocks_after_data = dummy_clocks_after_data;
}
