/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：YX6016N 双路前光驱动（冷光 GPIO6 / 暖光 GPIO7，LEDC PWM，占空比按板级上限缩放）。
 * English: YX6016N dual-channel frontlight driver (cool GPIO6 / warm GPIO7, LEDC PWM,
 * duty scaled by the board output cap). Ported from the vendor frontlight.cc.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// 初始化 LEDC 定时器与冷暖两路通道，输出保持 0；重复调用安全。
/// Initialize the LEDC timer and both channels with zero output; idempotent.
bool pn_frontlight_init(void);

/// 是否初始化成功。/ Whether initialization succeeded.
bool pn_frontlight_ready(void);

/// 设置冷/暖亮度百分比（0–100，物理占空比受 BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT 限制）。
/// Set cool/warm brightness in percent (0-100; physical duty is capped by the board limit).
/// 变化时打印 FLDBG: cool=%d warm=%d。/ Logs "FLDBG: cool=%d warm=%d" when the output changes.
void pn_frontlight_set(uint8_t cool_percent, uint8_t warm_percent);

/// 读取当前目标亮度（锁屏/待机时会暂时关闭输出，但目标值保留）。
/// Read the current target brightness (output is muted during lock/standby, targets are kept).
void pn_frontlight_get(uint8_t *cool_percent, uint8_t *warm_percent);

/// 立即关闭物理输出但保留目标亮度，供锁屏/待机使用。
/// Mute the physical output while keeping targets, for lock/standby.
void pn_frontlight_suspend(void);

/// 恢复按目标亮度输出。/ Resume output at the stored targets.
void pn_frontlight_resume(void);

#ifdef __cplusplus
}
#endif
