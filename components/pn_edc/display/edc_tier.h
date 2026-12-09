/*
 * edc_tier.h — 显示档位（压缩包 EDC 的 7 张灰阶表 + 三档选择器）
 *
 * 来源：交接包 edc_display.c/.h（逐字节取自固件 0x3C448520–0x3C448580、0x3C53BEA8）。
 * 语义：`show_mode` 0=高清16级 1=普通11级 2=极速3级；3=内部值(2级)，UI 不暴露。
 *
 * ⚠ 半字节序：EDC 固件是「偶像素 = 高半字节」；本工程（epdiy）是「偶像素 = 低半字节」。
 *    本文件默认按 **epdiy** 口径实现；若要把结果喂给 EDC 口径的缓冲，定义
 *    EDC_FB_NIBBLE_LOW_FIRST=0 切换。两者只差一行，但错了整幅图会"锯齿交错"。
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EDC_FB_NIBBLE_LOW_FIRST
#define EDC_FB_NIBBLE_LOW_FIRST 1   /* 1 = epdiy（偶像素低半字节）；0 = EDC（偶像素高半字节） */
#endif

typedef enum {
    EDC_MODE_HD = 0,      /* 16 级，恒等 */
    EDC_MODE_NORMAL = 1,  /* 11 级 */
    EDC_MODE_FAST = 2,    /* 3 级 */
    EDC_MODE_FULL = 3,    /* 2 级（内部值：全刷/自适应降档） */
} edc_mode_t;

extern const uint8_t edc_gray4[16];     /* 0x3C448520  4 级 */
extern const uint8_t edc_gray4b[16];    /* 0x3C448530  4 级偏移版 */
extern const uint8_t edc_gray5[16];     /* 0x3C448540  6 级 */
extern const uint8_t edc_gray16[16];    /* 0x3C448550  16 级线性 */
extern const uint8_t edc_gray_mix[16];  /* 0x3C448560  11 级 */
extern const uint8_t edc_gray3[16];     /* 0x3C448570  3 级 */
extern const uint8_t edc_gray2[16];     /* 0x3C448580  2 级 */
extern const uint8_t edc_bayer4[16];    /* 0x3C53BEA8  4×4 有序抖动 */

/// 主路径选表：0→gray16，1→gray_mix，2→gray3，3→gray2。
const uint8_t *edc_pick_table(edc_mode_t mode);

/// 条件分支（动画/快刷）：draw_mode 4=A2，6=GL16_FAST；极速档再降一档到 2 级。
const uint8_t *edc_pick_table_ex(edc_mode_t mode, int draw_mode,
                                 uint32_t cfg_a, int ctx10);

/// 4bpp 原地量化（每字节两像素）。use_dither: 非 0 且非 HD 时先做 4×4 有序抖动。
/// 依赖 width/height/stride 参数，无面板常量依赖。
void edc_tier_quantize(uint8_t *fb, int width, int height, int stride,
                       edc_mode_t mode, int use_dither);

/// 单像素查表。
static inline uint8_t edc_map_px(const uint8_t *tbl, unsigned v) {
    return tbl[v & 0x0F];
}

#ifdef __cplusplus
}
#endif
