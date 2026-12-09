/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * ===========================================================================
 * 临时桥接（阶段 5 建立；阶段 6 决策：保留）/ TEMPORARY BRIDGE (built in phase 5; kept by phase-6 decision)
 * ===========================================================================
 * 中文：
 *   上游 v1.3.6 的 `pn_personalization/include/pn_settings_ui.h` 无条件
 *   `#include "pn_ble_turner.h"`；设置 V2 的蓝牙页签（pn_settings_ble.inc）是
 *   “只读冻结视图模型”的纯绘制代码，全部控制意图通过 ui->request 交给产品层，
 *   真正调用 BLE 组件的只有一个纯格式化函数：
 *       pn_bt_addr_tail_hex()  —— 把 6 字节 BLE 地址末两字节格式化成 4 位十六进制。
 *
 *   本阶段按既定决策「BLE 保持关闭」：
 *     · 不启用 sdkconfig.ble-turner；
 *     · 不编译上游 pn_ble_turner.c / pn_ble_decode.c（NimBLE 依赖留在阶段 6）；
 *     · 只前移上游头文件 include/pn_ble_turner.h（逐字节对齐 v1.3.6）+
 *       本文件提供的唯一符号，使设置 V2 可以独立编译、链接、进固件。
 *
 *   编译期开关：PN_BLE_TURNER_BRIDGE_ENABLED，默认 1（桥接生效）。
 *
 * === 阶段 6 决策：保留桥接（本阶段不接真实 BLE）/ Phase-6 decision: keep the bridge ===
 *   评估结论：真实 BLE 不是「换 4 个文件」而是多一个产品层，风险过高，本阶段只记录：
 *     · 组件侧：pn_ble_turner.c（62,819 B）、pn_ble_decode.c（15,386 B）、
 *       上游 CMakeLists（126 B）、sdkconfig.ble-turner（2,715 B）+ NimBLE；
 *     · 产品侧：上游 main/device_ble.c 80,265 B、device_ble.h 11,650 B —— 全仓没有；
 *     · app_main 已经有 10 处 pn_device_ble_* 调用点（阶段 6b 随上游底版带入）。
 *   当前状态：app_main `#include "device_ble.h"`；因 CONFIG_PN_BLE_TURNER 未定义，
 *   该头文件走 static inline no-op 分支（上游自带的设计），10 个调用点全部编译为
 *   空操作，设置页蓝牙页签显示「未启用」。桥接只补 pn_bt_addr_tail_hex() 一个符号。
 *
 * === 阶段 7 接线清单（四步，来自阶段 5 原计划，未变）/ Phase-7 checklist ===
 *   1. 删除本文件 pn_ble_turner_bridge.c（或置 PN_BLE_TURNER_BRIDGE_ENABLED=0）；
 *   2. 用上游 v1.3.6 的 CMakeLists.txt 覆盖本目录的桥接版 CMakeLists.txt，即
 *        idf_component_register(SRCS "pn_ble_turner.c" "pn_ble_decode.c"
 *                               INCLUDE_DIRS "include"
 *                               REQUIRES pn_core pn_storage pn_reader)
 *   3. 放入上游 pn_ble_turner.c / pn_ble_decode.c，并把上游 main/device_ble.c/.h
 *      移植到 components/pn_main/（device_ble.h 已是上游逐字节 292f7999）；
 *   4. 叠加 sdkconfig.ble-turner，开启 NimBLE，然后才调用
 *      pn_settings_ui_set_ble()/消费 pn_settings_ui_ble_request()。
 *   注：组件环 pn_personalization → pn_ble_turner → pn_reader → pn_personalization
 *   与上游一致，不要「顺手消除」。
 *
 * English:
 *   Upstream v1.3.6 `pn_settings_ui.h` unconditionally includes "pn_ble_turner.h".
 *   The BLE settings tab is a frozen view-model renderer that only calls one pure
 *   formatting helper, `pn_bt_addr_tail_hex()`. BLE stays disabled in phase 6:
 *   a real port needs the whole product layer (upstream main/device_ble.c 80 KB)
 *   plus NimBLE, which is a phase of its own. app_main already carries the 10
 *   `pn_device_ble_*` call sites and includes device_ble.h, whose static-inline
 *   branch compiles them to no-ops while CONFIG_PN_BLE_TURNER is undefined.
 *   Phase 7 replaces this file and the bridged CMakeLists.txt as listed above.
 * ===========================================================================
 */
#include "pn_ble_turner.h"

#include <stdio.h>
#include <string.h>

#ifndef PN_BLE_TURNER_BRIDGE_ENABLED
#define PN_BLE_TURNER_BRIDGE_ENABLED 1 ///< 临时桥接开关：1=空实现（BLE 关闭）/ Temporary bridge: 1 = stub only (BLE off)
#endif

#if PN_BLE_TURNER_BRIDGE_ENABLED

/*
 * 与上游 v1.3.6 pn_ble_decode.c:47 逐字节等价的实现（仅此一个函数）。
 * Byte-for-byte equivalent to upstream v1.3.6 pn_ble_decode.c:47 (this one only).
 */
void pn_bt_addr_tail_hex(const pn_bt_addr_t *a, char out[5]) {
    if (!out) {
        return;
    }
    if (!a) {
        strcpy(out, "0000");
        return;
    }
    snprintf(out, 5u, "%02X%02X", (unsigned)a->val[4], (unsigned)a->val[5]);
}

#endif /* PN_BLE_TURNER_BRIDGE_ENABLED */
