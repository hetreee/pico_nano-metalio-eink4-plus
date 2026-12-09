/*
 * policy.h — 刷新/残影策略（压缩包档位语义 + 本机实测节奏）
 *
 * 决策（见 port/DECISIONS.md）：策略语义取压缩包，节奏参数取本机实测。
 *   · 首帧：GC16 from_white 清残影（本机实测：`epd_m47: 开机首帧 GC16 from_white`）
 *   · 周期：每 N 次局刷做一次全刷（本机实测 N=30；压缩包语义为 HISTORY_REBASE）
 *   · 失败：进入 state_unknown，下一次强制全刷并从白重建（对齐 `waveform failed → state_unknown`）
 *   · d：BLACK_CLEAN 档的"额外黑化次数"，由调用方在 full 前插入 d 次全黑相
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EDC_REFRESH_NONE = 0,
    EDC_REFRESH_FULL,     ///< GC16 全刷（清残影）
    EDC_REFRESH_PARTIAL,  ///< 局刷（wave38/44 等直驱波形）
    EDC_REFRESH_FAST,     ///< 二值快刷（wave15 / DU）
} edc_refresh_kind_t;

typedef struct {
    int partials_per_full;   ///< 多少次局刷后强制全刷（本机实测 30）
    int partials;            ///< 当前累计局刷次数
    int first_frame_done;    ///< 首帧是否已完成（未完成 → 强制 FULL）
    int state_unknown;       ///< 波形/电源失败标记 → 强制 FULL
    int extra_black_passes;  ///< d：全刷前的额外黑化次数（0 = 不做）
    uint32_t full_count;
    uint32_t partial_count;
    uint32_t fast_count;
    uint32_t fail_count;
} edc_refresh_policy_t;

typedef struct {
    int partials_per_full;   ///< 建议 30
    int extra_black_passes;  ///< 建议 0（BLACK_CLEAN 档再设 1/2）
} edc_refresh_cfg_t;

/// 初始化（partials_per_full<=0 时取 30）。
void edc_refresh_init(edc_refresh_policy_t *p, const edc_refresh_cfg_t *cfg);

/// 刷新前决策。big_change: 整页/大图/模式切换；dirty_pixels: 变化像素数（可为 0）。
/// 返回本次应使用的刷新类型。
edc_refresh_kind_t edc_refresh_begin(edc_refresh_policy_t *p, int dirty_pixels, int big_change);

/// 刷新完成后回报。ok=0 时进入 state_unknown（下次强制 FULL）。
void edc_refresh_done(edc_refresh_policy_t *p, edc_refresh_kind_t kind, int ok);

/// 波形/电源异常时外部也可直接置位。
void edc_refresh_invalidate(edc_refresh_policy_t *p);

/// 本次全刷前应插入的额外黑化次数（返回后不自动清零，由调用方决定）。
int edc_refresh_extra_black(const edc_refresh_policy_t *p);

/// 距离下次强制全刷还剩多少次局刷（可为负）。
int edc_refresh_partials_left(const edc_refresh_policy_t *p);

#ifdef __cplusplus
}
#endif
