/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_board_power.h — 本机（Metalio E-INK 4 Plus）软件关机脉冲。
 *
 * 中文：本机没有 CW32 PMU，按住电源键 8 s 不会由 PMU 断 EN。官方固件用
 * TCA9555 P1.3（PWR_KEY_PULSE）向开关机芯片发脉冲实现软件关机，这里复用它。
 *
 * English: this board has no CW32 PMU, so an 8 s power-key hold cannot cut EN in
 * the PMU. The vendor firmware software-powers-off by pulsing the power IC on
 * TCA9555 P1.3 (PWR_KEY_PULSE); this layer reuses exactly that path.
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/// 向开关机芯片发一轮关机脉冲（TCA9555 P1.3，高/低各 100 ms，共 15 次，约 3 s）。
/// 阻塞调用；扩展器未就绪时返回 ESP_ERR_INVALID_STATE，不触碰总线。
/// / Send one power-off pulse train to the power IC (TCA9555 P1.3, 100 ms high and
/// low, 15 times, about 3 s). Blocking; returns ESP_ERR_INVALID_STATE without
/// touching the bus when the IO expander is not ready.
esp_err_t pn_board_power_off_pulse(void);

#ifdef __cplusplus
}
#endif
