# Ripple / 白推移植：驱动侧需求清单（M2.1）

目标：让 pico_nano 的 ripple 引擎能安全运行在 CloudZao 驱动上。
本文只列**驱动必须满足的契约**，不含实现。

## 1. ripple 引擎对运行时的硬性假设（已从源码核实）

| 假设 | 源码位置 | 现状（CloudZao） | 差距 |
|---|---|---|---|
| 行宽必须等于 `PN_RIPPLE_COLUMNS`（684） | `ripple_lookup` 入口校验 | 驱动按 1216 列（native） | ❌ 不满足 |
| 传入的 `line` 指针必须落在 `active.difference` 缓冲内 | 同上（`at>=base` 且对齐） | 驱动传自己的行缓冲 | ❌ 不满足 |
| 每次 lookup 只处理**一相** | `ripple_build` 按 `frame` 取相 | 驱动一次跑完整段相 | ❌ 不满足 |
| 相位由上层按 tick 推进（`pn_device_ripple_ticks`） | `device_ripple.c` | 驱动内部状态机自行推进 | ❌ 不满足 |

结论：四项全部不满足，所以“挂钩子”必然崩，这与实测一致。

## 2. 驱动需要新增的能力（接口层）

```c
/* 1) 单相执行模式 */
esp_err_t epd_hl_update_area_phase(EpdiyHighlevelState* hl, enum EpdDrawMode mode,
                                   int temperature, EpdRect area, int phase_only);

/* 2) 暴露渲染行缓冲与行宽，供上层做 difference 缓冲对齐 */
const uint8_t* epd_render_line_buffer(void);
int            epd_render_line_width(void);

/* 3) 告知驱动：本次 LUT 由上层逐相提供（跳过内部相位推进） */
void epd_hl_set_external_phase_lut(bool enable);
```

## 3. 分步实施顺序（每步可独立验证）

| 步骤 | 内容 | 验证 |
|---|---|---|
| S1 | 驱动新增“单相执行”开关：`cycle_frames` 可被外部设为 1 | 传入 1 相波形时只刷一帧（画面应只变化一点点） |
| S2 | 让 `update_area` 接受外部提供的 1 相波形（`phases==1`） | 连续调用 N 次 = 跑完 N 相，画面逐相推进 |
| S3 | 行缓冲对齐：让 ripple 的 difference 缓冲按驱动行宽分配（或将驱动行宽改为 684 逻辑宽） | `ripple_lookup` 的入口校验不再 invalid |
| S4 | 接入 ripple：`--wrap` 打开，逐相推进 | 翻页不闪、无残影、不崩 |
| S5 | 扩展到水波纹/极速/退出 GC16 | 逐档验证 |

## 4. S1 的关键代码位置

`render.c` 中：

```c
frame_count = waveform_phases->phases;      // 相数决定帧数
render_context.cycle_frames = frame_count;
```

只要上层传入 `phases == 1` 的波形，驱动天然只跑一相 —— **S1 可能无需改代码，只需验证**。

## 5. S3 的两种做法

| 做法 | 说明 | 风险 |
|---|---|---|
| A. 改驱动行宽为 684 | 让 `epd_width()` 返回 684（PORTRAIT 已做）并核对 difference 缓冲布局 | 中，可能影响其他刷新路径 |
| B. 改 ripple 接受 1216 行宽 | 修改 `PN_RIPPLE_COLUMNS` 相关常量与带表划分 | 中，需重算带表数量与 ghost 账本尺寸 |

> 建议先做 A（驱动侧），因为 ripple 表是 pico_nano 原生参数，不宜改动。

## 6. 风险与回退

- 每步单独提交；S1/S2 只影响新开关，不改变默认可由 `git revert` 回退
- S3 涉及行宽，必须先在静态测试图验证（白底黑字 + 灰阶 + 边框）
- 崩机时 USB 复位；必要时切回 `stable-*` 分支

## 7. S1 结论（已验证）

驱动已提供单相执行能力：

`c
void epd_set_phase_limit(int frames);   // render.c
if (s_phase_limit > 0 && render_context.cycle_frames > s_phase_limit)
    render_context.cycle_frames = s_phase_limit;
`

- 传入 phases==1 的波形 → 只跑 1 帧
- 或调用 epd_set_phase_limit(1) → 强制 1 相
- **无需修改驱动代码**

因此 S2 只需让上层用 carrier_wave（phases=1）逐 tick 提交即可。
