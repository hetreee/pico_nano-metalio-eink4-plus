/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：已保存 WiFi 列表与当前网络的内部 A/B 记录。
 * English: internal A/B record of saved WiFi profiles and the active choice.
 * 冻结：不写NVS、不记录日志；明文仅存内部data分区，临时缓冲用后清零；忘记网络写入空记录而非擦除。
 * Frozen: no NVS writes or logging; plaintext lives only on the internal data partition, temporary buffers are wiped after use; forgetting writes an empty record instead of erasing.
 */
#pragma once
#include "pn_journal.h"
#define PN_NETWORK_SSID_MAX 32
#define PN_NETWORK_PASSWORD_MAX 63
typedef struct {
    char ssid[PN_NETWORK_SSID_MAX+1]; ///< 1–32字节UTF8名称，空表示未保存 / 1–32 byte UTF-8 name, empty when nothing is saved
    char password[PN_NETWORK_PASSWORD_MAX+1]; ///< 空（开放网络）或8–63个可打印ASCII / Empty (open network) or 8–63 printable ASCII characters
} pn_network_credentials_t;
#define PN_NETWORK_SCAN_MAX 8 ///< 最强的八个不同网络 / Eight strongest distinct networks
typedef struct {
    char names[PN_NETWORK_SCAN_MAX][PN_NETWORK_SSID_MAX+1]; ///< 按信号排序 / Sorted by signal
    unsigned count; ///< 去重后的可显示名称数 / Displayable distinct SSIDs
} pn_network_scan_t;
#define PN_NETWORK_MAX 3 ///< 一个日志记录可容纳的最长凭据组数 / Full-length credential sets that fit in one journal record
typedef struct {
    char names[PN_NETWORK_MAX][PN_NETWORK_SSID_MAX+1]; ///< 网络名，供设置页显示 / SSIDs for display in Settings
    unsigned count,active; ///< 已保存数量与当前网络索引 / Saved count and active index
} pn_network_names_t;
/// 读取全部名称，不向调用者返回口令。/ List names without returning passwords.
pn_status_t pn_network_names(const pn_journal_io_t *io,pn_network_names_t *out);
/// 按名称选择已保存网络。/ Select a saved network by name.
pn_status_t pn_network_select(const pn_journal_io_t *io,const char *ssid);
/// 替换指定网络或忘记该网络，过期名称拒绝写入。/ Replace or forget a named profile, rejecting stale names.
pn_status_t pn_network_replace(const pn_journal_io_t *io,const char *old_ssid,const pn_network_credentials_t *credentials);
/// 校验SSID与口令范围；空SSID仅在allow_empty时有效。/ Validate SSID and password ranges; an empty SSID is valid only when allow_empty is set.
pn_status_t pn_network_validate(const pn_network_credentials_t *credentials,bool allow_empty);
/// 绑定root下network.a/b，不建目录。/ Bind network.a/b under root without creating directories.
pn_status_t pn_network_files(pn_journal_files_t *files,pn_media_t *media,const pn_media_lease_t *lease,const char *root,pn_journal_io_t *io);
/// 读取；无记录EMPTY，已忘记则输出空SSID并返回OK；错误不改输出。
/// Load; EMPTY without a record, OK with an empty SSID after forgetting; errors keep the output.
pn_status_t pn_network_load(const pn_journal_io_t *io,pn_network_credentials_t *credentials);
/// 保存或以空SSID表示忘记；失败可能已提交，调用方应重读。/ Save, or forget with an empty SSID; failures may have committed, so reload.
pn_status_t pn_network_save(const pn_journal_io_t *io,const pn_network_credentials_t *credentials);
/// 清零口令等内存。/ Wipe credential memory.
void pn_network_wipe(pn_network_credentials_t *credentials);
