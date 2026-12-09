/*
 * wave_tables.h — 压缩包波形表注册表（epdiy 布局：[phase][to][from/4]，MSB 先）
 *
 * 数据由 gen_wave.py 从 handoff_v4/code 下的 waveNN_edc.h 逐字节生成，**不要手改**
 * （edc_wave_data.inc / edc_wave_meta.inc）。
 *
 * 质量结论（实测，2026-12-01）：
 *   wave38 / wave44 / wave57 : 对角净冲量 0、c1==c2（38/44/57）、11 级可分辨 → 可作驱动波形
 *   wave15 / du              : 二值（只驱动 0/15）
 *   gc16                     : 对角 ±1，全刷型（会闪）
 *   gl16                     : 对角 −6、DC 失衡 → **仅参照，勿用**（usable = 0）
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *name;
    int phases;                     ///< 相数
    const uint8_t (*data)[16][4];   ///< [phase][to][from/4]
    uint32_t crc32_expected;
    unsigned usable;                ///< 0 = 仅参照（DC 失衡）
    const char *note;
} edc_wave_t;

/// 按名字取表（"wave38" / "wave44" / "wave57" / "wave15" / "du" / "gc16" / "gl16"）。
const edc_wave_t *edc_wave_get(const char *name);

/// 按序号取表，越界返回 NULL。
const edc_wave_t *edc_wave_at(int index);

/// 表数量。
int edc_wave_count(void);

/// 标准 CRC32（多项式 0xEDB88320），与文档值同口径。
uint32_t edc_crc32(const void *data, size_t len);

/// 开机自检：逐表算 CRC 与预期比对。返回不一致的表数（0 = 全部通过）；
/// 失败时把失败表名写进 err（可为 NULL）。
int edc_wave_verify_all(char *err, size_t cap);

#ifdef __cplusplus
}
#endif
