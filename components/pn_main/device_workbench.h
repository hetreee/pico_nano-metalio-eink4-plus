/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_workbench.h"
/// 开始/结束AI看板对串口的使用。/ Acquire or release workbench use of the serial port.
bool pn_device_workbench_open(void);
void pn_device_workbench_close(void);
/// 在产品线程读取最近完整快照。/ Read the latest complete snapshot on the product thread.
void pn_device_workbench_poll(pn_workbench_t *work,uint64_t now);
/// 诊断版本由其唯一串口读取任务分派整行。/ The diagnostic image dispatches complete lines from its sole serial reader.
void pn_device_workbench_diag_line(const char *line);
