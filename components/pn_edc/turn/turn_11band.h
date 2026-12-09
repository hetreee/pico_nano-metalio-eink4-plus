/*
 * turn_11band.h — 翻页呈现（压缩包配方：11 条带 × 三拍 × GL16）
 *
 * 依据（交接包 docs/翻页特效_逆向结果.md §9.6 + 本机实测）：
 *   原机是"逐条局刷 + 灰度波形"的物理结果，不是软件动画；
 *   三拍：新60/旧60 → 新20/旧80 → 新100/旧0；
 *   本机实测参考：6 带 / 27 拍 / 429–541 ms（作为时间上限）。
 *
 * 本模块只负责"合成每一拍的画面并回调刷新"，不碰驱动、不碰波形。
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EDC_FB_NIBBLE_LOW_FIRST
#define EDC_FB_NIBBLE_LOW_FIRST 1
#endif

typedef void (*edc_turn_refresh_fn)(void *ctx, int x0, int y0, int x1, int y1);

typedef struct {
    int bands;    ///< 条数（压缩包 11；本机 6）
    int taps;     ///< 每条带几拍（压缩包 3）
    int reverse;  ///< 1 = 从下往上（压缩包方向），0 = 从上往下
} edc_turn11_cfg_t;

/** 默认配方：11 带 × 3 拍 × 反向。 */
extern const edc_turn11_cfg_t edc_turn11_default;

/** 总拍数 = bands * taps。 */
int edc_turn11_states(const edc_turn11_cfg_t *cfg);

/**
 * 播放一次翻页。
 *   old_img / new_img : 4bpp，stride=(w+1)/2，长度 stride*h
 *   fb                : 4bpp 工作缓冲（会被反复改写）
 *   refresh           : 把 [x0,y0)-(x1,y1)（右下开区间）推到屏上
 * 返回实际回调次数；参数非法返回 -1。
 */
int edc_turn11_play(const edc_turn11_cfg_t *cfg,
                    const uint8_t *old_img, const uint8_t *new_img,
                    uint8_t *fb, int w, int h, int stride,
                    edc_turn_refresh_fn refresh, void *ctx);

/**
 * 只合成第 state 拍（便于单步调试/录像对帧）。返回该拍刷新的行范围。
 */
int edc_turn11_compose(const edc_turn11_cfg_t *cfg, int state,
                       const uint8_t *old_img, const uint8_t *new_img,
                       uint8_t *fb, int w, int h, int stride,
                       int *y0_out, int *y1_out);

#ifdef __cplusplus
}
#endif
