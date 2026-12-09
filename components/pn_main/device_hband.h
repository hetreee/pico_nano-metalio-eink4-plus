/* SPDX-License-Identifier: Apache-2.0
 * 中文：edcbook「横条」式翻页——把面板有效区域按逻辑行切成 N 条，逐条单独下发局部刷新；每条带仍走 GL16 与账本白推，
 * 条带之间让出 CPU，全部条带成功后只做一次 back_fb 回写。相位错开实现保留在 device_ripple.c，由开关选择。
 * English: edcbook-style horizontal bands: split the panel's effective area into N logical row bands and push one local
 * refresh per band, each still on GL16 with the ghost-ledger white push; the CPU is yielded between bands and back_fb is
 * written back once after every band succeeded. The phase-stagger engine stays in device_ripple.c behind the switch. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "epd_highlevel.h"
#include "epd_waveform.h"

/// 编译期开关：1=横条逐条（默认），0=保留原相位错开水波纹；运行期还可用 pn_device_hband_enable() 覆盖。
/// Compile-time switch: 1 = band-by-band (default), 0 = keep the phase-stagger ripple; pn_device_hband_enable() overrides at runtime.
#ifndef PN_HBAND_ENABLE
#define PN_HBAND_ENABLE 0   /* 冻结：横条方案待驱动支持按带扫描后再启 */
#endif

/// 条带数（建议 12–16；面板逻辑高 1216 行等分）。耗时与条带数成正比，见 device_hband.c 顶部口径。
/// Band count (12-16 suggested; the 1216 logical rows split evenly). Cost grows linearly with it, see the note atop device_hband.c.
#ifndef PN_HBAND_COUNT
#define PN_HBAND_COUNT 12
#endif

/// 每条带允许的相数上限：0=用波形全表（默认，画质完整）；>0 时调用驱动现有 epd_set_phase_limit 截断，
/// 只用于压总耗时，代价是该带迁移未走完（灰阶不全、残影增多）。
/// Per-band phase cap: 0 = use the whole waveform table (default, full quality); > 0 truncates through the driver's existing
/// epd_set_phase_limit, only to bound the total turn time, at the price of unfinished transitions in that band.
#ifndef PN_HBAND_PHASE_LIMIT
#define PN_HBAND_PHASE_LIMIT 0
#endif

/// 一次横条翻页的结果摘要（日志/测试）。/ Summary of one band sweep for logs and tests.
typedef struct {
    int bands;          ///< 实际条带数 / Bands actually used
    int rows_first;     ///< 首条带的逻辑行数 / Logical rows of the first driven band
    int rows_last;      ///< 末条带的逻辑行数 / Logical rows of the last driven band
    int phases;         ///< 波形相数（每带相数上限为 0 时的全表相数）/ Waveform phases (full table when the per-band cap is 0)
    int skipped;        ///< 驱动前导保持相跳过相数 / Phases dropped by the driver's leading-hold skip
    int scanned;        ///< 真正下发扫描的条带数 / Bands that actually scanned
    bool white_push;    ///< 本次是否启用账本白推 / Whether the ledger white push ran
    uint32_t pushed;    ///< 白推改写的像素数 / Pixels rewritten by the white push
    uint64_t elapsed_ms;///< 整次横条耗时 / Total sweep time
} pn_device_hband_info_t;

/// 运行期开关（默认取 PN_HBAND_ENABLE）。/ Runtime switch (defaults to PN_HBAND_ENABLE).
void pn_device_hband_enable(bool on);
bool pn_device_hband_enabled(void);

/// 逐条刷新整幅有效区域：逻辑行等分成 bands 条，每条只驱动自己那一列范围内的像素（其余行照常走时钟保持），
/// 条带之间 vTaskDelay(1) 让出 CPU；有变化的带才真正扫描，无变化的带只记一行日志。reverse 为真时从末带向首带推进
/// （与上一页镜像的相位错开一致）。
/// white_push 为真时先按残影账本把账上保持纯白的「已显示参考」临时改黑，使每条带的差分成为 0→15 纯白推。
/// 全部条带成功后才用一次 memcpy 把整帧 front_fb 回写到 back_fb；失败则让下一次清残影退回整页。
/// Sweep the effective area band by band: logical rows split into bands, each band drives only the pixels inside its own
/// native column range (the remaining rows clock holds), and vTaskDelay(1) yields the CPU between bands. Only bands with
/// changes really scan; an unchanged band just logs one line. With reverse the sweep walks from the last band back to the
/// first, mirroring the previous-page phase stagger. With white_push the shown reference of ledger pixels staying pure
/// white is temporarily turned black, so every band's difference becomes the 0->15 white push. Only after every band
/// succeeded is back_fb written from front_fb with a single memcpy; on failure the next clean falls back to the whole page.
enum EpdDrawError pn_device_hband_refresh(EpdiyHighlevelState *hl,const EpdWaveform *waveform,enum EpdDrawMode mode,int temperature,bool white_push,bool reverse,int bands,pn_device_hband_info_t *info);
