/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_types.h"
/// 读取 TCA P0 并映射成上游 pico_nano 的睡眠位（bit5=真实 TPS65185 PWR_GOOD）；失败不修改输出，不改变挂载缓存。
/// Read TCA P0 and map it to the upstream pico_nano sleep bits (bit5 = real TPS65185 PWR_GOOD); leave outputs unchanged on failure and never mutate mount caches.
pn_status_t pn_device_card_inputs(uint8_t *inputs);
/// 只读卡检测：OK有卡，STALE_MEDIA确认无卡，IO读取失败；不改变挂载缓存。
/// Read-only card detect: OK present, STALE_MEDIA confirmed absent, IO read failure; never mutate mount caches.
pn_status_t pn_device_card_presence(void);
