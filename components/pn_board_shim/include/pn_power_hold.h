/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_power_hold.h — 板级“电源保持”端口
 *
 * 中文：官方 CloudZao 固件在 boards/common/power/ 下有一整层供电实现
 * （power_hw.cc + topology/eink4_plus_power_hw.cc + cx25601n/charger_control.cc）。
 * 本工程 a-plan 移植时该子树没有一起带过来（git diff master..a-plan 可见 13 个文件
 * 被删），于是上电后没有任何代码把下面两件事维持住：
 *   1) 开关机芯片的关机输入（TCA P1.3）保持低、共享轨（P1.2/P1.4）保持高；
 *   2) 充电器 CX25601N 的电源通路按官方口径配置好（关掉插入时的 D+/D- 检测、
 *      HIZ=0、I2C 看门狗关闭、充电使能）。本工程此前一个充电器寄存器都不写。
 * 本模块只做这两件事，并统一打 PWRHOLD 日志，不碰睡眠/按键语义。
 *
 * English: the vendor firmware ships a whole power layer under
 * boards/common/power/. The a-plan port dropped that subtree (13 files removed in
 * git diff master..a-plan), so after boot nothing keeps either of these alive:
 *   1) the power IC's shutdown input (TCA P1.3) low and the shared rails
 *      (P1.2/P1.4) high;
 *   2) the CX25601N charger power path configured the way the vendor configures it
 *      (auto D+/D- detection off, HIZ=0, I2C watchdog off, charge enabled). This
 *      port did not write a single charger register before.
 * This module does only those two things and logs them under PWRHOLD; sleep and key
 * semantics are untouched.
 */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 断言电源保持：共享轨 TCA 锁存 + 充电器电源通路（上电后 / 事件驱动）
 * @param why 触发来源，仅用于日志（"boot" / "vbus" / ……），可为 NULL
 * @return 两者都成功返回 ESP_OK；TCA 不在或任一写失败返回对应错误（可重试）
 * @note 扩展器未就绪/读写失败时每 200 ms 重试、最多 10 次；每次先回读 TCA 输出
 *       锁存判断漂移，已处于运行态则不写（仍回读确认），因此可在任意任务上下文重复调用。
 */
esp_err_t pn_power_hold_assert(const char* why);

/**
 * @brief 周期复检：锁存被改回非运行态时重新断言并打 PWRHOLD: keep
 * @return 成功返回 ESP_OK；扩展器不在或写失败返回对应错误
 */
esp_err_t pn_power_hold_keep(void);

/**
 * @brief 关机脉冲前放开保持，之后由产品层发 TCA P1.3 脉冲
 * @param why 触发来源，仅用于日志，可为 NULL
 */
void pn_power_hold_release(const char* why);

/**
 * @brief 启动周期复检任务（幂等；重复调用无副作用）
 * @return 成功返回 ESP_OK，任务创建失败返回 ESP_ERR_NO_MEM
 */
esp_err_t pn_power_hold_start(void);

/** @brief 最近一次 assert 是否已把保持断言到位（诊断用） */
bool pn_power_hold_ready(void);

#ifdef __cplusplus
}
#endif
