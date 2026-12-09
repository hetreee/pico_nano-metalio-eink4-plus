/*
 * board_display_port.h — 把四个模块接到板级驱动上的胶合层
 *
 * 分工：
 *   edc_tier      ← 档位量化（出图前）
 *   wave_tables   ← 选波形（按刷新类型）
 *   policy        ← 全刷/局刷决策（30 次、首帧、失败重建）
 *   turn_11band   ← 翻页合成（11 带 × 三拍）
 *
 * 本层只做"选表 + 调 ops + 记录耗时"，不包含任何 epdiy 调用；
 * epdiy/驱动由集成方实现 edc_port_ops_t。
 */
#pragma once

#include <stdint.h>

#include "../display/edc_tier.h"
#include "../refresh/policy.h"
#include "../turn/turn_11band.h"
#include "../wave/wave_tables.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /// 把波形装进驱动（对应 epdiy 的 epd_hl_set_waveform / EpdWaveformPhases）。返回 0 成功。
    int (*waveform_select)(const edc_wave_t *w);
    /// 用当前波形刷一块区域（右下开区间）。
    int (*refresh_area)(int x0, int y0, int x1, int y1);
    /// 电源（可为 NULL：由驱动自己管）。
    int (*power_on)(void);
    int (*power_off)(void);
} edc_port_ops_t;

typedef struct {
    const edc_port_ops_t *ops;
    edc_refresh_policy_t pol;
    edc_mode_t mode;
    int w, h, stride;
    const edc_wave_t *wave_full;     ///< 全刷用（默认 gc16）
    const edc_wave_t *wave_partial;  ///< 局刷用（默认 wave38）
    const edc_wave_t *wave_fast;     ///< 快刷用（默认 du）
    const edc_wave_t *wave_turn;     ///< 翻页条带用（默认 wave38，对角 0）
    uint32_t last_refresh_ms;
    uint32_t total_refresh_ms;
} edc_port_t;

typedef struct {
    edc_mode_t mode;                 ///< 默认 EDC_MODE_HD
    int partials_per_full;           ///< 默认 30
    const char *wave_full;           ///< 默认 "gc16"
    const char *wave_partial;        ///< 默认 "wave38"
    const char *wave_fast;           ///< 默认 "du"
    const char *wave_turn;           ///< 默认 "wave38"
} edc_port_cfg_t;

/// 初始化：解析波形名、初始化策略。返回 0 成功；-1 参数错；-2 波形名不存在。
int edc_port_init(edc_port_t *p, const edc_port_ops_t *ops,
                  int w, int h, int stride, const edc_port_cfg_t *cfg);

/// 整页显示：按策略选全刷/局刷/快刷 → 选波形 → 刷全屏。
/// 返回 0 成功；-1 参数错；-2 驱动失败；-3 波形不存在。
int edc_port_show(edc_port_t *p, const uint8_t *fb, int dirty_pixels, int big_change);

/// 翻页：11 带 × 三拍；逐带刷新。返回 0 成功，负数失败；实际回调次数写入 *out_calls。
int edc_port_turn(edc_port_t *p, const uint8_t *old_fb, const uint8_t *new_fb,
                  uint8_t *work_fb, const edc_turn11_cfg_t *cfg, int *out_calls);

#ifdef __cplusplus
}
#endif
