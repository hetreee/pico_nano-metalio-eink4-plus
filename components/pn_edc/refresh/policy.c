/*
 * policy.c — 刷新/残影策略实现（纯逻辑，无硬件依赖）
 */
#include "policy.h"

#define EDC_DEFAULT_PARTIALS_PER_FULL 30

void edc_refresh_init(edc_refresh_policy_t *p, const edc_refresh_cfg_t *cfg) {
    if (!p) return;
    p->partials_per_full = (cfg && cfg->partials_per_full > 0)
                               ? cfg->partials_per_full
                               : EDC_DEFAULT_PARTIALS_PER_FULL;
    p->extra_black_passes = cfg ? cfg->extra_black_passes : 0;
    p->partials = 0;
    p->first_frame_done = 0;
    p->state_unknown = 0;
    p->full_count = 0;
    p->partial_count = 0;
    p->fast_count = 0;
    p->fail_count = 0;
}

edc_refresh_kind_t edc_refresh_begin(edc_refresh_policy_t *p, int dirty_pixels,
                                     int big_change) {
    if (!p) return EDC_REFRESH_FULL;

    /* 首帧 / 状态未知 / 计数到顶 / 大改 → 全刷 */
    if (!p->first_frame_done || p->state_unknown ||
        p->partials >= p->partials_per_full || big_change) {
        return EDC_REFRESH_FULL;
    }

    /* 极小改动（< 64 像素）用二值快刷；其余走局刷 */
    if (dirty_pixels >= 0 && dirty_pixels < 64) {
        return EDC_REFRESH_FAST;
    }
    return EDC_REFRESH_PARTIAL;
}

void edc_refresh_done(edc_refresh_policy_t *p, edc_refresh_kind_t kind, int ok) {
    if (!p) return;
    if (!ok) {
        p->state_unknown = 1;
        p->fail_count++;
        return;
    }

    switch (kind) {
        case EDC_REFRESH_FULL:
            p->partials = 0;
            p->first_frame_done = 1;
            p->state_unknown = 0;
            p->full_count++;
            break;
        case EDC_REFRESH_PARTIAL:
            p->partials++;
            p->partial_count++;
            break;
        case EDC_REFRESH_FAST:
            /* 快刷也计入局刷预算的一半，避免无限快刷累积残影 */
            p->partials++;
            p->fast_count++;
            break;
        default:
            break;
    }
}

void edc_refresh_invalidate(edc_refresh_policy_t *p) {
    if (p) p->state_unknown = 1;
}

int edc_refresh_extra_black(const edc_refresh_policy_t *p) {
    return p ? p->extra_black_passes : 0;
}

int edc_refresh_partials_left(const edc_refresh_policy_t *p) {
    if (!p) return 0;
    return p->partials_per_full - p->partials;
}
