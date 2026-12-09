/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_pmu_native.h — Metalio E-INK 4 Plus（CloudZao 硬件）板级电源/时间后端。
 *
 * 本机没有 CW32 PMU；时间来自 PCF8563 RTC，电量/充电来自 BQ27220 + CX25601N。
 * 该后端由 read_pico_pmu.c 在探测不到 0x2A 时选用，向上提供同一套 pmu_snapshot_t。
 *
 * Board power/time back end for Metalio E-INK 4 Plus (CloudZao hardware).
 * This board has no CW32 PMU: time comes from the PCF8563 RTC and battery/charge
 * from the BQ27220 gauge plus the CX25601N charger. read_pico_pmu.c selects this
 * back end when 0x2A does not answer and exposes the same pmu_snapshot_t upward.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "read_pico_pmu.h"

#ifdef __cplusplus
extern "C" {
#endif

/// 板级 I2C 地址（与 board_cfg.h / 官方固件一致）。
/// / Board I2C addresses, matching board_cfg.h and the vendor firmware.
#define PN_PMU_NATIVE_RTC_ADDR 0x51     /* PCF8563 */
#define PN_PMU_NATIVE_GAUGE_ADDR 0x55   /* BQ27220 */
#define PN_PMU_NATIVE_CHARGER_ADDR 0x6B /* CX25601N */

/// 探测 RTC/电量计/充电器并起键盘采样。总线未就绪时返回 ESP_ERR_INVALID_STATE。
/// / Probe RTC/gauge/charger and start key sampling. Returns ESP_ERR_INVALID_STATE
/// when the shared I2C bus is not ready yet (caller may retry).
esp_err_t pn_pmu_native_init(void);
void pn_pmu_native_deinit(void);

/// 回放最近 90 条 PMU 采样（时间顺序，`PMURING[n]` 行）并清空环形缓冲。
/// 插 USB 时自动触发；此入口留给以后手动诊断。
/// / Replay the latest 90 PMU samples oldest-first (`PMURING[n]` lines) and clear the
/// ring. Triggered automatically when USB is plugged back in; exposed for future
/// manual diagnostics.
void pn_pmu_native_ring_dump(void);

/// 后端始终可用：按键走本地 GPIO，电量/时间缺失只影响对应字段。
/// / The back end is always usable: keys are a local GPIO and a missing gauge or
/// RTC only clears the matching snapshot fields.
bool pn_pmu_native_ready(void);
const pmu_snapshot_t* pn_pmu_native_get(void);

/// 只刷新电量/充电/按键状态（供页面轮询）。
/// / Refresh battery/charge/key state only, for page polling.
esp_err_t pn_pmu_native_poll(void);
/// 刷新电量并在需要时读一次 RTC。
/// / Refresh the battery and read the RTC when needed.
esp_err_t pn_pmu_native_refresh(void);

/// 兼容 PMU 命令字：TIME_GET / TIME_SYNC / HOST_READY。
/// / PMU command compatibility: TIME_GET / TIME_SYNC / HOST_READY.
esp_err_t pn_pmu_native_cmd(uint16_t code, const uint8_t* payload, uint8_t plen);

esp_err_t pn_pmu_native_vcom_get(int* out_mv);
esp_err_t pn_pmu_native_uid_get(uint8_t out[PMU_CHIP_UID_LEN]);
void pn_pmu_native_drain_events(void);
bool pn_pmu_native_take_key_short(void);
bool pn_pmu_native_take_key_wakeup(void);
/// 取走“电源键按住满 8 s”的一次性关机请求；产品层负责闪屏 + TCA9555 P1.3 脉冲。
/// / Take the one-shot 8 s power-key power-cut request; the product layer runs the
/// screen flash plus the TCA9555 P1.3 pulse.
bool pn_pmu_native_take_forced_off(void);
esp_err_t pn_pmu_native_report_ready(void);

#ifdef __cplusplus
}
#endif
