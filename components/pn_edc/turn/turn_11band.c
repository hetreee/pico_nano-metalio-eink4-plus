/*
 * turn_11band.c — 11 带 × 三拍翻页合成（压缩包配方）
 */
#include "turn_11band.h"

#include <string.h>

const edc_turn11_cfg_t edc_turn11_default = {11, 3, 1};

/* 三拍的新页占比（压缩包口径：新60/旧60 → 新20/旧80 → 新100/旧0）。
 * 口径说明：原文档写的是"边界混合比例"，这里落成"带内新页权重"，
 * 视觉上等价于"新旧同时浮现、逐渐让位"。 */
static const int k_tap_new_pct[3] = {60, 80, 100};

static inline int row_bytes(int w) { return (w + 1) >> 1; }

static inline unsigned get_px(const uint8_t *row, int x) {
#if EDC_FB_NIBBLE_LOW_FIRST
    return (x & 1) ? (unsigned)(row[x >> 1] >> 4) : (unsigned)(row[x >> 1] & 0x0Fu);
#else
    return (x & 1) ? (unsigned)(row[x >> 1] & 0x0Fu) : (unsigned)(row[x >> 1] >> 4);
#endif
}

static inline void put_px(uint8_t *row, int x, unsigned v) {
    uint8_t *q = row + (x >> 1);
    v &= 0x0Fu;
#if EDC_FB_NIBBLE_LOW_FIRST
    if (x & 1) *q = (uint8_t)((*q & 0x0Fu) | (uint8_t)(v << 4));
    else       *q = (uint8_t)((*q & 0xF0u) | (uint8_t)v);
#else
    if (x & 1) *q = (uint8_t)((*q & 0xF0u) | (uint8_t)v);
    else       *q = (uint8_t)((*q & 0x0Fu) | (uint8_t)(v << 4));
#endif
}

int edc_turn11_states(const edc_turn11_cfg_t *cfg) {
    if (!cfg || cfg->bands <= 0 || cfg->taps <= 0) return 0;
    return cfg->bands * cfg->taps;
}

int edc_turn11_compose(const edc_turn11_cfg_t *cfg, int state,
                       const uint8_t *old_img, const uint8_t *new_img,
                       uint8_t *fb, int w, int h, int stride,
                       int *y0_out, int *y1_out) {
    if (!cfg || !old_img || !new_img || !fb || w <= 0 || h <= 0 || stride <= 0) return -1;
    if (cfg->bands <= 0 || cfg->taps <= 0) return -1;

    const int band_index = state / cfg->taps;   /* 0..bands-1 */
    const int tap = state % cfg->taps;          /* 0..taps-1 */
    if (band_index >= cfg->bands) return -1;

    /* 本拍的新页占比：taps==3 用固定 60/80/100，其它按线性 */
    int pct;
    if (cfg->taps == 3) {
        pct = k_tap_new_pct[tap];
    } else {
        pct = (tap + 1) * 100 / cfg->taps;
    }

    /* 带几何：按行切分；reverse=1 时从底部开始 */
    const int rows = h / cfg->bands;
    int band = band_index;
    if (cfg->reverse) band = cfg->bands - 1 - band_index;
    int y0 = band * rows;
    int y1 = (band == cfg->bands - 1) ? h : (band + 1) * rows;

    const int rb = row_bytes(w);
    /* 已扫过的带 = 新页；未扫到的 = 旧页；当前带 = 混合 */
    for (int y = 0; y < h; y++) {
        const uint8_t *src;
        int blend;
        if (cfg->reverse) {
            /* 底部的带先完成 */
            blend = (y >= y0 && y < y1) ? 1 : 0;
            int done = (y >= y1);
            src = done ? new_img : (blend ? NULL : old_img);
        } else {
            blend = (y >= y0 && y < y1) ? 1 : 0;
            int done = (y < y0);
            src = done ? new_img : (blend ? NULL : old_img);
        }

        uint8_t *dst = fb + (size_t)y * (size_t)stride;
        if (!blend) {
            memcpy(dst, src, (size_t)rb);
            continue;
        }
        /* 混合行 */
        const uint8_t *o = old_img + (size_t)y * (size_t)stride;
        const uint8_t *n = new_img + (size_t)y * (size_t)stride;
        for (int x = 0; x < w; x++) {
            unsigned ov = get_px(o, x);
            unsigned nv = get_px(n, x);
            unsigned v = (unsigned)((nv * (unsigned)pct + ov * (unsigned)(100 - pct)) / 100u);
            put_px(dst, x, v);
        }
    }

    if (y0_out) *y0_out = y0;
    if (y1_out) *y1_out = y1;
    return 0;
}

int edc_turn11_play(const edc_turn11_cfg_t *cfg,
                    const uint8_t *old_img, const uint8_t *new_img,
                    uint8_t *fb, int w, int h, int stride,
                    edc_turn_refresh_fn refresh, void *ctx) {
    const int states = edc_turn11_states(cfg);
    if (states <= 0 || !refresh) return -1;

    int calls = 0;
    for (int st = 0; st < states; st++) {
        int y0 = 0, y1 = 0;
        if (edc_turn11_compose(cfg, st, old_img, new_img, fb, w, h, stride, &y0, &y1) != 0)
            return -1;
        refresh(ctx, 0, y0, w, y1);
        calls++;
    }
    return calls;
}
