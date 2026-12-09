# ===========================================================================
# 临时桥接（阶段 5 建立；阶段 6 决策：保留）/ TEMPORARY BRIDGE (phase 5; kept in phase 6)
# ---------------------------------------------------------------------------
# 上游 v1.3.6 此目录为：
#   idf_component_register(SRCS "pn_ble_turner.c" "pn_ble_decode.c"
#                          INCLUDE_DIRS "include"
#                          REQUIRES pn_core pn_storage pn_reader)
#
# 阶段 6 评估后决定本阶段仍不接真实 BLE（需上游 main/device_ble.c 整层 + NimBLE，
# 风险高，见 pn_ble_turner_bridge.c 顶部「阶段 6 决策」）；SRCS 保持只编桥接。
# 阶段 7 用上游这一行整体覆盖本文件即可。
#
# Phase 7: replace this whole file with the upstream one-liner above.
# ===========================================================================
idf_component_register(SRCS "pn_ble_turner_bridge.c" INCLUDE_DIRS "include" REQUIRES pn_core pn_storage pn_reader)
