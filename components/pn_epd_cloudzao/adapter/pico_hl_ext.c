/*
 * pico_hl_ext.c — pico_nano 效果层在 CloudZao 驱动上的扩展适配（A 方案）
 *
 * 语义来源（逐条注明）：
 *  - epd_hl_animate_hook  : pn_epd/.../highlevel.c（hook_diff_cb + lcd_set_phase_diff_hook + epd_set_phase_limit）
 *  - epd_set_phase_limit  : pn_epd/.../render.c（截断 cycle_frames）
 *  - lcd_set_phase_diff_hook : P5 已加入 CloudZao render_lcd.c
 */
#include <stdint.h>
#include <string.h>
#include "epdiy.h"
#include "epd_highlevel.h"
#include "output_lcd/render_lcd.h"

/* ---- 相数上限（C4）---- */
static int s_phase_limit = 0;
int epd_phase_limit_get(void) { return s_phase_limit; }
void epd_set_phase_limit(int n) { s_phase_limit = (n > 0) ? n : 0; }

/* ---- 逐相动画（C2）---- */
static epd_anim_diff_fn s_hook_fn = NULL;
static void* s_hook_user = NULL;

static const uint8_t* hook_diff_cb(void* user, int phase) {
    (void)user;
    return s_hook_fn ? s_hook_fn(s_hook_user, phase) : NULL;
}

enum EpdDrawError epd_hl_animate_hook(EpdiyHighlevelState* state, epd_anim_diff_fn cb, void* user,
                                      int n, enum EpdDrawMode mode, int temperature) {
    if (!state || !cb || n <= 0) return EPD_DRAW_INVALID_CROP;
    s_hook_fn = cb;
    s_hook_user = user;
    lcd_set_phase_diff_hook(hook_diff_cb, NULL);
    epd_set_phase_limit(n);
    EpdRect full = epd_full_screen();
    uint8_t* d0 = (uint8_t*)cb(user, 0);
    enum EpdDrawError err = epd_draw_base(full, d0, full,
        MODE_PACKING_1PPB_DIFFERENCE | mode, temperature, NULL, NULL, state->waveform);
    epd_set_phase_limit(0);
    lcd_set_phase_diff_hook(NULL, NULL);
    if (err == EPD_DRAW_SUCCESS) {
        const int fb_size = epd_width() / 2 * epd_height();
        memcpy(state->back_fb, state->front_fb, (size_t)fb_size);
    }
    return err;
}
