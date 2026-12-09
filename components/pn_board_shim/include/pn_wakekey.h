/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_wakekey.h — TCA9555 共享 INT#（GPIO2）的浅睡唤醒与电源键原始判定。
 *
 * 中文：电源键是 TCA9555 P1.7，睡眠期间 CPU 不能访问 I2C；任一 TCA 输入变化都会
 * 把开漏 INT# 拉低，因此把 INT# 所在 GPIO2 配成浅睡唤醒源，醒来后再读 P1.7 区分
 * “电源键”与其它输入变化。GPIO2 在 ESP32-S31 上属于 RTC IO 0..7，可用 EXT1；
 * EXT1 不可用时退回普通 GPIO 低电平唤醒。
 *
 * English: the power key is TCA9555 P1.7 and the CPU cannot reach I2C while asleep.
 * Any input change pulls the open-drain INT# low, so arm the INT# pin (GPIO2) as a
 * light-sleep wake source and read P1.7 after wake to tell the power key apart from
 * other input changes. GPIO2 is an RTC IO (0..7) on ESP32-S31, so EXT1 is available;
 * fall back to a plain GPIO low-level wake when EXT1 cannot be armed.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/// 把 TCA9555 INT# 配成浅睡唤醒源；成功返回 ESP_OK，两种方式都失败时返回错误。
/// / Arm TCA9555 INT# for light sleep; returns ESP_OK, or an error when both methods fail.
esp_err_t pn_board_wakekey_arm(void);

/// 取消本模块加的 EXT1/GPIO 唤醒源；不动定时器，也不动触摸自己的 GPIO 引脚。
/// / Drop this module's EXT1/GPIO wake source; leave the timer and the touch GPIO alone.
void pn_board_wakekey_disarm(void);

/// 清共享 INT 的挂起状态：GPIO2 中断状态位 + TCA9555 P0/P1 读口释放锁存，
/// 并等待开漏线上拉释放。返回清后 GPIO2 电平：1=空闲高，0=仍被拉低。
/// / Clear the shared INT pending state: the GPIO2 interrupt-status bit, the TCA9555
/// P0/P1 read-released latches, then wait for the open-drain line to rise. Returns the
/// GPIO2 level afterwards: 1=idle high, 0=still asserted.
int pn_board_wakekey_clear_pending(void);

/// 当前生效的唤醒方式："ext1"、"gpio" 或 "none"（静态字符串）。
/// / Active wake method: "ext1", "gpio" or "none" (static strings).
const char *pn_board_wakekey_method(void);

/// 唤醒后恢复 GPIO2 的普通数字输入配置（EXT1 睡眠时会把焊盘路由到 RTC）。
/// / Restore GPIO2 as a normal digital input after wake (EXT1 routes the pad to RTC).
esp_err_t pn_board_wakekey_restore_pin(void);

/// INT# 是否仍被 TCA 拉低；用于区分“共享 INT 唤醒”与触摸等其它 GPIO 唤醒。
/// / Whether INT# is still asserted, distinguishing a shared-INT wake from touch/other GPIO.
bool pn_board_wakekey_int_low(void);

/// 唤醒后恢复共享 I2C：探测 TCA9555，失败则复位总线再试一次。
/// / Restore the shared I2C after wake: probe the TCA9555, reset the bus and retry once on failure.
esp_err_t pn_board_wakekey_bus_ready(void);

/// 读 TCA9555 Port1 原始输入；失败前先恢复总线。返回 0 成功，-1 失败。
/// / Read raw TCA9555 Port1 input, restoring the bus first on failure. 0 on success, -1 on error.
int pn_board_wakekey_read_port1(uint8_t *value);

/// 读电源键原始电平：1=按下（P1.7 低）、0=松开、-1=读取失败。
/// / Raw power-key level: 1=pressed (P1.7 low), 0=released, -1=read error.
int pn_board_wakekey_power_key(void);

#ifdef __cplusplus
}
#endif
