/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：前置光冷/暖两路亮度偏好，保存在内部状态目录 frontlight.a / frontlight.b。
 * English: Frontlight cool/warm brightness preferences stored in internal frontlight.a/b.
 */
#pragma once
#include "pn_journal.h"

#define PN_LIGHT_PERCENT_MAX 100  ///< 单路亮度上限 / Per-channel brightness ceiling
#define PN_LIGHT_STEP_PERCENT 5   ///< 设置页步进档位 / Step used by the settings page
#define PN_LIGHT_DEFAULT_COOL 0   ///< 无历史记录时冷光关闭 / Cool off when no record exists
#define PN_LIGHT_DEFAULT_WARM 0   ///< 无历史记录时暖光关闭 / Warm off when no record exists

typedef struct {
    uint8_t cool;  ///< 冷光亮度百分比 0–100 / Cool brightness percent
    uint8_t warm;  ///< 暖光亮度百分比 0–100 / Warm brightness percent
} pn_light_prefs_t;

/// 默认两路全关。/ Default both channels off.
pn_light_prefs_t pn_light_prefs_default(void);
/// 绑定 root 下 frontlight.a/b，不建目录。/ Bind frontlight.a/b under root without creating directories.
pn_status_t pn_light_prefs_files(pn_journal_files_t *files, pn_media_t *media,
                                 const pn_media_lease_t *lease, const char *root,
                                 pn_journal_io_t *io);
/// 读取偏好；无记录返回 PN_EMPTY，错误保持输出不变。
/// Load preferences; EMPTY when absent, errors preserve the output.
pn_status_t pn_light_prefs_load(const pn_journal_io_t *io, pn_light_prefs_t *out);
/// 保存合法偏好（百分比 0–100）。/ Save valid preferences (percent 0-100).
pn_status_t pn_light_prefs_save(const pn_journal_io_t *io, const pn_light_prefs_t *prefs);
/// 直接从状态目录加载（无记录返回 PN_OK 并写默认值，错误保持输出）。
/// Load directly from state_dir (absent returns PN_OK with defaults; errors preserve the output).
pn_status_t pn_light_prefs_load_dir(pn_media_t *state_media, const char *state_dir,
                                    pn_light_prefs_t *out);
/// 直接保存到状态目录。/ Save directly into state_dir.
pn_status_t pn_light_prefs_save_dir(pn_media_t *state_media, const char *state_dir,
                                    const pn_light_prefs_t *prefs);
