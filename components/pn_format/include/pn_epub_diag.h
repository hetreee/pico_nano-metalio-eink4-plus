/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：EPUB打开链路的分段诊断日志宏；只输出状态，不改变解析行为。
 * English: Segmented diagnostic logging macros for the EPUB open path; output only, never changing parse behavior.
 * 中文：EPUBW用于可容错的资源缺失；警告不影响成功路径。
 * English: EPUBW marks tolerable resource losses; warnings never affect the success path.
 */
#pragma once
#if defined(ESP_PLATFORM)
#include "esp_log.h"
#define EPUBDBG(fmt,...) ESP_LOGI("EPUBDBG",fmt,##__VA_ARGS__)
#define EPUBW(fmt,...) ESP_LOGW("EPUBW",fmt,##__VA_ARGS__)
#else
#include <stdio.h>
#define EPUBDBG(fmt,...) (printf("EPUBDBG: " fmt "\n",##__VA_ARGS__),(void)0)
#define EPUBW(fmt,...) (printf("EPUBW: " fmt "\n",##__VA_ARGS__),(void)0)
#endif
