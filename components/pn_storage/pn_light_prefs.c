/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：前置光亮度 A/B 存储，魔数 PNFL 版本 1，固定 8 字节载荷（保留字节为 0）。
 * English: Frontlight brightness A/B journal, magic PNFL version 1, fixed 8-byte
 * payload with one reserved zero byte.
 */
#include "pn_light_prefs.h"

#include <stdio.h>
#include <string.h>

#define PAYLOAD_SIZE 8
_Static_assert(PAYLOAD_SIZE <= PN_JOURNAL_PAYLOAD_MAX, "pn_light_prefs exceeds journal payload");

static bool valid_percent(uint8_t value) {
    return value <= (uint8_t)PN_LIGHT_PERCENT_MAX;
}

pn_light_prefs_t pn_light_prefs_default(void) {
    return (pn_light_prefs_t){.cool = PN_LIGHT_DEFAULT_COOL, .warm = PN_LIGHT_DEFAULT_WARM};
}

pn_status_t pn_light_prefs_files(pn_journal_files_t *files, pn_media_t *media,
                                 const pn_media_lease_t *lease, const char *root,
                                 pn_journal_io_t *io) {
    if (!root || !*root) {
        return PN_INVALID;
    }
    char a[PN_JOURNAL_PATH_MAX], b[PN_JOURNAL_PATH_MAX];
    int n = snprintf(a, sizeof a, "%s/frontlight.a", root);
    if (n < 0 || (size_t)n >= sizeof a) {
        return PN_LIMIT;
    }
    n = snprintf(b, sizeof b, "%s/frontlight.b", root);
    if (n < 0 || (size_t)n >= sizeof b) {
        return PN_LIMIT;
    }
    return pn_journal_files_init(files, media, lease, a, b, io);
}

pn_status_t pn_light_prefs_load(const pn_journal_io_t *io, pn_light_prefs_t *out) {
    if (!io || !out) {
        return PN_INVALID;
    }
    pn_record_t record;
    pn_status_t status = pn_journal_load(io, &record);
    if (status != PN_OK) {
        return status;
    }
    if (record.size != PAYLOAD_SIZE || memcmp(record.payload, "PNFL", 4)) {
        return PN_CORRUPT;
    }
    if (record.payload[4] != 1 || record.payload[5] != 0) {
        return PN_UNSUPPORTED;
    }
    if (!valid_percent(record.payload[6]) || !valid_percent(record.payload[7])) {
        return PN_CORRUPT;
    }
    out->cool = record.payload[6];
    out->warm = record.payload[7];
    return PN_OK;
}

pn_status_t pn_light_prefs_save(const pn_journal_io_t *io, const pn_light_prefs_t *prefs) {
    if (!io || !prefs || !valid_percent(prefs->cool) || !valid_percent(prefs->warm)) {
        return PN_INVALID;
    }
    const uint8_t payload[PAYLOAD_SIZE] = {'P', 'N', 'F', 'L', 1, 0, prefs->cool, prefs->warm};
    return pn_journal_save(io, payload, sizeof payload);
}

pn_status_t pn_light_prefs_load_dir(pn_media_t *state_media, const char *state_dir,
                                    pn_light_prefs_t *out) {
    if (!state_media || !state_dir || !*state_dir || !out) {
        return PN_INVALID;
    }
    pn_media_lease_t lease = {0};
    pn_status_t status = pn_media_acquire(state_media, PN_MEDIA_READ, &lease);
    if (status != PN_OK) {
        return status;
    }
    pn_journal_files_t files;
    pn_journal_io_t io;
    pn_light_prefs_t value = pn_light_prefs_default();
    status = pn_light_prefs_files(&files, state_media, &lease, state_dir, &io);
    if (status == PN_OK) {
        status = pn_light_prefs_load(&io, &value);
    }
    (void)pn_media_release(state_media, &lease);
    if (status == PN_EMPTY) {
        value = pn_light_prefs_default();
        status = PN_OK;
    }
    if (status == PN_OK) {
        *out = value;
    }
    return status;
}

pn_status_t pn_light_prefs_save_dir(pn_media_t *state_media, const char *state_dir,
                                    const pn_light_prefs_t *prefs) {
    if (!state_media || !state_dir || !*state_dir || !prefs) {
        return PN_INVALID;
    }
    pn_media_lease_t lease = {0};
    pn_status_t status = pn_media_acquire(state_media, PN_MEDIA_WRITE, &lease);
    if (status != PN_OK) {
        return status;
    }
    pn_journal_files_t files;
    pn_journal_io_t io;
    status = pn_light_prefs_files(&files, state_media, &lease, state_dir, &io);
    if (status == PN_OK) {
        status = pn_light_prefs_save(&io, prefs);
    }
    (void)pn_media_release(state_media, &lease);
    return status;
}
