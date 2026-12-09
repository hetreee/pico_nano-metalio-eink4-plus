/*
 * pn_scan.c — 扫描适配器实现
 *
 * 三个关注点：
 *   1) 旋转：逻辑 684×1216（左像素低半字节）→ 原生 1216×684
 *   2) 档位 → epdiy 模式映射
 *   3) 三风格复用（CRISP/FAST/RIPPLE）在 M3 已验证
 *
 * SPDX-License-Identifier: MIT
 */
#include "pn_scan.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#include "epd_display.h"
#include "epd_highlevel.h"
#include "epd_panel.h"

#define TAG "pn_scan"

#define NATIVE_W  PN_SCAN_NATIVE_W
#define NATIVE_H  PN_SCAN_NATIVE_H
#define FB_STRIDE (NATIVE_W / 2)
#define FB_BYTES  ((size_t)FB_STRIDE * NATIVE_H)

#define RIP_PHASES 20
#define RIP_SEG     7
#define RIP_TAPS    3

static EpdiyHighlevelState *s_hl;
static uint8_t *s_fb;                       /* 原生帧（驱动前端缓冲副本） */
static uint8_t *s_rip_diff[RIP_TAPS];       /* RIPPLE 三段差分 */


/* RIPPLE 逐相回调：20 相分 3 段（0-6/7-13/14-19） */
static const uint8_t *rip_hook(void *user, int phase) {
    (void)user;
    if (phase < 0 || phase >= RIP_PHASES) return NULL;
    const int tap = phase < RIP_SEG ? 0 : (phase < 2 * RIP_SEG ? 1 : 2);
    return s_rip_diff[tap];
}

/* ------------------------------------------------------------- 档位映射 */

/* pn_refresh_t → epdiy 绘制模式；返回 -1 表示该档位由专用路径处理 */
static int profile_mode(pn_refresh_t p) {
    switch (p) {
        case PN_REFRESH_GC16:      return MODE_GC16;
        case PN_REFRESH_GL16:      return MODE_GL16;
        case PN_REFRESH_DU:        return MODE_DU;
        case PN_REFRESH_CRISP:     return MODE_GL16;   /* 完整相数，无截断 */
        case PN_REFRESH_FAST_TURN: return MODE_DU;
        case PN_REFRESH_RIPPLE:
        case PN_REFRESH_RIPPLE_REVERSE:
        case PN_REFRESH_RIPPLE_CLEAN:
        case PN_REFRESH_RIPPLE_CLEAN_REVERSE:
            return -1;                                  /* 走逐相路径 */
        default:                   return MODE_GC16;
    }
}

/* --------------------------------------------------------------- 初始化 */

int pn_scan_init(void) {
    s_hl = EpdPanel_GetHighlevelState();
    if (!s_hl) return -1;

    s_fb = epd_hl_get_framebuffer(s_hl);
    if (!s_fb) return -1;

    for (int i = 0; i < RIP_TAPS; i++) {
        s_rip_diff[i] = heap_caps_aligned_alloc(64, 2 * FB_BYTES, MALLOC_CAP_SPIRAM);
        if (!s_rip_diff[i]) return -1;
    }
    return 0;
}

/* ------------------------------------------------------------- 帧提交 */

/*
 * 逻辑帧 → 原生帧。
 * 实测轴向：原生 x = 竖屏纵向（0=顶），原生 y = 竖屏横向（0=右）。
 * 故：nx = y（纵向同向），ny = (LOGICAL_W - 1 - x)（横向翻转）。
 */
int pn_scan_commit(const pn_frame_t *frame) {
    if (!frame || !frame->pixels || !s_fb) return -1;
    if (frame->width != PN_SCAN_LOGICAL_W || frame->height != PN_SCAN_LOGICAL_H) return -1;
    if (frame->stride < (size_t)(PN_SCAN_LOGICAL_W / 2)) return -1;

    for (int y = 0; y < PN_SCAN_LOGICAL_H; y++) {
        const uint8_t *src = frame->pixels + (size_t)y * frame->stride;
        const int nx = y;
        for (int x = 0; x < PN_SCAN_LOGICAL_W; x++) {
            const uint8_t shade = (x & 1) ? (uint8_t)(src[x >> 1] >> 4) : (uint8_t)(src[x >> 1] & 0x0F);
            const int ny = PN_SCAN_LOGICAL_W - 1 - x;
            uint8_t *dst = s_fb + (size_t)ny * FB_STRIDE;
            if (nx & 1) dst[nx >> 1] = (uint8_t)((dst[nx >> 1] & 0x0F) | (uint8_t)(shade << 4));
            else        dst[nx >> 1] = (uint8_t)((dst[nx >> 1] & 0xF0) | shade);
        }
    }
    return 0;
}

/* ------------------------------------------------------------- 刷新 */

static int refresh_whole(pn_refresh_t profile) {
    const int mode = profile_mode(profile);
    if (mode < 0) return -1;

    epd_poweron();
    const enum EpdDrawError e = epd_hl_update_screen(s_hl, (enum EpdDrawMode)mode, 25);
    epd_poweroff();
    return e == EPD_DRAW_SUCCESS ? 0 : -1;
}

/* RIPPLE：一次刷新内分 3 段数据；差分相对当前显示帧计算 */
static int refresh_ripple(pn_refresh_t profile) {
    static const int kPct[RIP_TAPS] = { 60, 20, 100 };
    uint8_t *tmp = heap_caps_aligned_alloc(64, FB_BYTES, MALLOC_CAP_SPIRAM);
    if (!tmp) return -1;

    for (int i = 0; i < RIP_TAPS; i++) {
        for (size_t k = 0; k < FB_BYTES; k++) {
            const unsigned o = s_hl->back_fb[k], n = s_fb[k];
            unsigned out = 0;
            for (int half = 0; half < 2; half++) {
                const unsigned sh = half ? 4u : 0u;
                const unsigned ov = (o >> sh) & 0x0F, nv = (n >> sh) & 0x0F;
                const unsigned v = (nv * (unsigned)kPct[i] + ov * (unsigned)(100 - kPct[i])) / 100u;
                out |= (v & 0x0F) << sh;
            }
            tmp[k] = (uint8_t)out;
        }
        const EpdRect full = epd_full_screen();
        epd_difference_image_cropped(tmp, s_hl->back_fb, full, (uint8_t *)s_rip_diff[i],
                                     s_hl->dirty_lines, s_hl->dirty_columns);
    }

    epd_poweron();
    const enum EpdDrawError e = epd_hl_animate_hook(s_hl, rip_hook, NULL, RIP_PHASES, MODE_DU, 25);
    epd_poweroff();
    heap_caps_free(tmp);
    (void)profile;
    if (e == EPD_DRAW_SUCCESS) {                 /* 同步内部状态，避免下次差分起点错误 */
        memcpy(s_hl->front_fb, s_fb, FB_BYTES);
        memcpy(s_hl->back_fb, s_fb, FB_BYTES);
    }
    return e == EPD_DRAW_SUCCESS ? 0 : -1;
}

int pn_scan_refresh(pn_refresh_t profile) {
    if (!s_hl) return -1;
    if (profile_mode(profile) < 0) return refresh_ripple(profile);
    return refresh_whole(profile);
}

/* ------------------------------------------------------------- 任务 */

void pn_scan_task(void *arg) {
    pn_display_t *display = (pn_display_t *)arg;
    if (!display) return;

    for (;;) {
        pn_display_job_t job;
        if (pn_display_start(display, &job) != PN_OK) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        const bool ok = (pn_scan_commit(job.frame) == 0) &&
                        (pn_scan_refresh(job.profile) == 0);
        pn_display_complete(display, &job, ok);
        if (!ok) ESP_LOGW(TAG, "scan failed profile=%d", (int)job.profile);
    }
}
