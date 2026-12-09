#pragma once

#include "../output_common/render_context.h"

/**
 * Lighten / darken picels using the LCD driving method.
 */
void epd_push_pixels_lcd(RenderContext_t* ctx, short time, int color);

/**
 * Do a full update cycle with a configured context.
 */
void lcd_do_update(RenderContext_t* ctx);

/**
 * Worker thread for output calculation.
 * In LCD mode, both threads do the same thing.
 */
void lcd_calculate_frame(RenderContext_t* ctx, int thread_id);

// P5: 逐相差分钩子（pico_nano 水波纹用）。签名与 pn_epd/.../render_lcd.h:18 一致。
typedef const uint8_t* (*lcd_phase_diff_fn)(void* user, int phase_index);
void lcd_set_phase_diff_hook(lcd_phase_diff_fn fn, void* user);

/* P6: prefill 行数 */
void epd_lcd_set_prefill_lines(int n);
int epd_lcd_prefill_lines(void);
