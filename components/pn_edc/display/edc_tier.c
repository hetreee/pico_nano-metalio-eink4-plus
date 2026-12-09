/*
 * edc_tier.c — 7 张灰阶表 + 选表 + 量化（压缩包口径）
 */
#include "edc_tier.h"

#include <stddef.h>

/* ---- 原样数据（固件 0x3C448520–0x3C448580） ---- */
const uint8_t edc_gray4[16]    = {0, 0, 0, 5, 5, 5, 5, 5, 10, 10, 10, 10, 10, 15, 15, 15};
const uint8_t edc_gray4b[16]   = {0, 0, 0, 0, 0, 5, 5, 5, 5, 5, 10, 10, 10, 15, 15, 15};
const uint8_t edc_gray5[16]    = {0, 0, 3, 3, 3, 6, 6, 6, 9, 9, 9, 12, 12, 12, 15, 15};
const uint8_t edc_gray16[16]   = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
const uint8_t edc_gray_mix[16] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 15, 15, 15, 15};
const uint8_t edc_gray3[16]    = {0, 0, 0, 0, 0, 0, 6, 6, 6, 6, 6, 15, 15, 15, 15, 15};
const uint8_t edc_gray2[16]    = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15};

/* ---- 原样数据（固件 0x3C53BEA8） ---- */
const uint8_t edc_bayer4[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

const uint8_t *edc_pick_table(edc_mode_t mode) {
    switch (mode) {
        case EDC_MODE_HD:     return edc_gray16;
        case EDC_MODE_NORMAL: return edc_gray_mix;
        case EDC_MODE_FAST:   return edc_gray3;
        case EDC_MODE_FULL:   return edc_gray2;
        default:              return edc_gray16;
    }
}

const uint8_t *edc_pick_table_ex(edc_mode_t mode, int draw_mode,
                                 uint32_t cfg_a, int ctx10) {
    static const uint8_t *const by_addr[7] = {
        edc_gray4, edc_gray4b, edc_gray5, edc_gray16,
        edc_gray_mix, edc_gray3, edc_gray2
    };
    if (draw_mode == 4) return by_addr[(int)mode & 3];   /* MODE_A2 */
    if (draw_mode == 6) return edc_gray5;                /* MODE_GL16_FAST */
    if (mode == EDC_MODE_FAST && (cfg_a & 0x0Cu) == 0u && ctx10 == 0)
        return edc_gray2;                                /* 极速降档 → 2 级 */
    return edc_pick_table(mode);
}

void edc_tier_quantize(uint8_t *fb, int width, int height, int stride,
                       edc_mode_t mode, int use_dither) {
    const uint8_t *tbl = edc_pick_table(mode);
    if (!fb || width <= 0 || height <= 0 || stride <= 0) return;

    for (int y = 0; y < height; y++) {
        uint8_t *row = fb + (size_t)y * (size_t)stride;
        for (int x = 0; x < width; x++) {
            int idx = x >> 1;
#if EDC_FB_NIBBLE_LOW_FIRST
            int low = (x & 1) == 0;                     /* epdiy：偶像素低半字节 */
#else
            int low = (x & 1) != 0;                     /* EDC：偶像素高半字节 */
#endif
            unsigned v = low ? (unsigned)(row[idx] & 0x0Fu) : (unsigned)(row[idx] >> 4);

            if (use_dither && mode != EDC_MODE_HD) {
                int t = edc_bayer4[(y & 3) * 4 + (x & 3)];
                int q = (int)v * 16 + t - 8;
                if (q < 0) q = 0;
                if (q > 255) q = 255;
                v = (unsigned)(q >> 4);
            }

            uint8_t o = tbl[v & 0x0Fu];
            if (low) row[idx] = (uint8_t)((row[idx] & 0xF0u) | o);
            else     row[idx] = (uint8_t)((row[idx] & 0x0Fu) | (uint8_t)(o << 4));
        }
    }
}
