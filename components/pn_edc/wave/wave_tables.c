/*
 * wave_tables.c — 波形表注册表 + CRC 自检
 * 数据来自 edc_wave_data.inc / edc_wave_meta.inc（gen_wave.py 生成）。
 */
#include "wave_tables.h"

#include <stdio.h>
#include <string.h>

#include "edc_wave_data.inc"

static const edc_wave_t s_tables[] = {
#include "edc_wave_meta.inc"
};

#define EDC_WAVE_COUNT ((int)(sizeof(s_tables) / sizeof(s_tables[0])))

const edc_wave_t *edc_wave_at(int index) {
    if (index < 0 || index >= EDC_WAVE_COUNT) return NULL;
    return &s_tables[index];
}

int edc_wave_count(void) { return EDC_WAVE_COUNT; }

const edc_wave_t *edc_wave_get(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < EDC_WAVE_COUNT; i++) {
        if (strcmp(s_tables[i].name, name) == 0) return &s_tables[i];
    }
    return NULL;
}

uint32_t edc_crc32(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

int edc_wave_verify_all(char *err, size_t cap) {
    int bad = 0;
    if (err && cap) err[0] = '\0';
    for (int i = 0; i < EDC_WAVE_COUNT; i++) {
        const edc_wave_t *t = &s_tables[i];
        size_t bytes = (size_t)t->phases * 64u;
        uint32_t got = edc_crc32(t->data, bytes);
        if (got != t->crc32_expected) {
            bad++;
            if (err && cap) {
                size_t used = strlen(err);
                snprintf(err + used, cap - used, "%s%s(0x%08X!=0x%08X)",
                         used ? "," : "", t->name, (unsigned)got,
                         (unsigned)t->crc32_expected);
            }
        }
    }
    return bad;
}
