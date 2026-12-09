/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * device_wakekey.h — 锁屏浅睡的共享 INT 唤醒分类。
 *
 * 中文：TCA9555 INT# 同时承载电源键 P1.7 与其它输入变化；唤醒后必须先判 P1.7，
 * 只有电源键才交回产品层解锁，其它变化继续入睡。判定与日志集中在实现文件里，
 * 睡眠循环只消费结果，不改原有触摸/PMU 语义。
 *
 * English: TCA9555 INT# carries the power key P1.7 together with other input
 * changes. After wake, classify P1.7 first; only the power key returns to the
 * product layer for unlock, while other changes go back to sleep. The decision and
 * logs live in the implementation so the sleep loop only consumes the result and the
 * existing touch/PMU semantics stay intact.
 */
#pragma once

#include <stdbool.h>

#include "esp_sleep.h"

#ifdef __cplusplus
extern "C" {
#endif

/// 配置 TCA INT# 为浅睡唤醒源；失败时调用方不得入睡，应保持清醒轮询。
/// / Arm TCA INT# for light sleep; on failure the caller must stay awake instead of sleeping.
bool pn_device_wakekey_arm(void);

/// 取消本模块的唤醒源；可重复调用。/ Drop this module's wake source; safe to call repeatedly.
void pn_device_wakekey_disarm(void);

/// 处理一次浅睡唤醒：1=电源键，0=共享 INT 的其它变化（继续睡），-1=不是 TCA INT。
/// 0 和 1 都写出 WAKEKEY 日志；-1 不写，交给触摸等原有路径。
/// / Classify one wake: 1=power key, 0=another shared-INT change (keep sleeping),
/// -1=not the TCA INT. Both 0 and 1 emit the WAKEKEY log; -1 stays silent for touch.
int pn_device_wakekey_handle_wake(esp_sleep_wakeup_cause_t cause);

#ifdef __cplusplus
}
#endif
