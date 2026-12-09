/*
 * board_display_port.c — 模块胶合实现（纯逻辑，无驱动依赖）
 */
#include "board_display_port.h"

#include <string.h>

#include "board_hal.h"

static uint32_t now_ms_or_zero(void) {
    const board_hal_t *h = board_hal_get();
    return (h && h->now_ms) ? h->now_ms() : 0u;
}

static const edc_wave_t *pick(const char *name) {
    return name ? edc_wave_get(name) : NULL;
}

int edc_port_init(edc_port_t *p, const edc_port_ops_t *ops,
                  int w, int h, int stride, const edc_port_cfg_t *cfg) {
    if (!p || !ops || !ops->refresh_area || w <= 0 || h <= 0 || stride <= 0) return -1;
    memset(p, 0, sizeof(*p));
    p->ops = ops;
    p->w = w;
    p->h = h;
    p->stride = stride;
    p->mode = cfg ? cfg->mode : EDC_MODE_HD;

    edc_refresh_cfg_t rc = {
        .partials_per_full = cfg ? cfg->partials_per_full : 30,
        .extra_black_passes = 0,
    };
    edc_refresh_init(&p->pol, &rc);

    p->wave_full = pick(cfg && cfg->wave_full ? cfg->wave_full : "gc16");
    p->wave_partial = pick(cfg && cfg->wave_partial ? cfg->wave_partial : "wave38");
    p->wave_fast = pick(cfg && cfg->wave_fast ? cfg->wave_fast : "du");
    p->wave_turn = pick(cfg && cfg->wave_turn ? cfg->wave_turn : "wave38");

    if (!p->wave_full || !p->wave_partial || !p->wave_fast || !p->wave_turn) return -2;
    if (!p->wave_full->usable || !p->wave_partial->usable || !p->wave_fast->usable)
        return -2;
    return 0;
}

static int select_wave(edc_port_t *p, edc_refresh_kind_t kind, const edc_wave_t **out) {
    switch (kind) {
        case EDC_REFRESH_FULL:    *out = p->wave_full; break;
        case EDC_REFRESH_PARTIAL: *out = p->wave_partial; break;
        case EDC_REFRESH_FAST:    *out = p->wave_fast; break;
        default: return -1;
    }
    return p->ops->waveform_select ? p->ops->waveform_select(*out) : 0;
}

int edc_port_show(edc_port_t *p, const uint8_t *fb, int dirty_pixels, int big_change) {
    (void)fb;   /* 帧缓冲由驱动持有；本层只做决策与提交 */
    if (!p || !p->ops) return -1;

    edc_refresh_kind_t kind = edc_refresh_begin(&p->pol, dirty_pixels, big_change);
    const edc_wave_t *w = NULL;
    if (select_wave(p, kind, &w) != 0) return -3;

    if (p->ops->power_on && p->ops->power_on() != 0) {
        edc_refresh_invalidate(&p->pol);
        return -2;
    }

    uint32_t t0 = now_ms_or_zero();
    int rc = p->ops->refresh_area(0, 0, p->w, p->h);
    uint32_t dt = now_ms_or_zero() - t0;
    if (dt) {
        p->last_refresh_ms = dt;
        p->total_refresh_ms += dt;
    }

    if (p->ops->power_off) (void)p->ops->power_off();
    edc_refresh_done(&p->pol, kind, rc == 0);
    return rc == 0 ? 0 : -2;
}

/* turn_11band 的刷新回调上下文 */
typedef struct {
    edc_port_t *p;
    int calls;
} turn_ctx_t;

static void turn_refresh(void *ctx, int x0, int y0, int x1, int y1) {
    turn_ctx_t *t = (turn_ctx_t *)ctx;
    if (!t || !t->p || !t->p->ops || !t->p->ops->refresh_area) return;
    if (t->p->ops->refresh_area(x0, y0, x1, y1) == 0) t->calls++;
}

int edc_port_turn(edc_port_t *p, const uint8_t *old_fb, const uint8_t *new_fb,
                  uint8_t *work_fb, const edc_turn11_cfg_t *cfg, int *out_calls) {
    if (!p || !p->ops || !old_fb || !new_fb || !work_fb) return -1;
    if (out_calls) *out_calls = 0;

    /* 翻页用对角净冲量为 0 的波形（默认 wave38），保证只驱动变化像素 */
    if (p->ops->waveform_select && p->ops->waveform_select(p->wave_turn) != 0) return -3;
    if (p->ops->power_on && p->ops->power_on() != 0) {
        edc_refresh_invalidate(&p->pol);
        return -2;
    }

    turn_ctx_t tc = {p, 0};
    const edc_turn11_cfg_t *use = cfg ? cfg : &edc_turn11_default;
    int rc = edc_turn11_play(use, old_fb, new_fb, work_fb, p->w, p->h, p->stride,
                             turn_refresh, &tc);

    if (p->ops->power_off) (void)p->ops->power_off();
    if (out_calls) *out_calls = tc.calls;
    return rc < 0 ? -2 : 0;
}
