/*
 * pn_scan.h — pico_nano 显示任务 → epdiy 驱动的扫描适配器
 *
 * 职责边界：
 *   pn_display 负责缓冲与任务调度（不碰硬件）；
 *   本组件消费 pn_display_job_t，按刷新档位驱动面板，完成后归还缓冲。
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>

#include "pn_display.h"
#include "pn_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 逻辑帧 ↔ 面板原生帧：逻辑竖屏 684×1216，原生横屏 1216×684（4bpp） */
#define PN_SCAN_LOGICAL_W 684
#define PN_SCAN_LOGICAL_H 1216
#define PN_SCAN_NATIVE_W  1216
#define PN_SCAN_NATIVE_H  684

/* 初始化：分配原生帧缓冲与差分缓冲，绑定到 epdiy 高层状态。返回 0 成功。 */
int pn_scan_init(void);

/* 把一帧逻辑画面提交到面板（内部做旋转与半字节重排）。 */
int pn_scan_commit(const pn_frame_t *frame);

/* 按档位刷新一次；CRISP/FAST_TURN/RIPPLE 使用各自专用路径。 */
int pn_scan_refresh(pn_refresh_t profile);

/* 扫描任务：循环消费 pn_display 的 job，直至 display 被销毁。 */
void pn_scan_task(void *arg);

#ifdef __cplusplus
}
#endif
