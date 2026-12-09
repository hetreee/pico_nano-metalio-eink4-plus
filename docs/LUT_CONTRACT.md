# LUT 契约对照表（M1 产出）

范围：`epdiy`（pico_nano 侧）与 CloudZao 驱动（本机 S31）在 LUT 生成与查表上的契约差异。
标注 **待核对** 的条目需要在 M2 前用源码逐行确认。

## 1. 函数签名（已核对一致）

```c
typedef void (*lut_build_func_t)(uint8_t* lut, const EpdWaveformPhases* phases, int frame);
typedef void (*lut_func_t)(const uint32_t* line_buffer, uint8_t* epd_input,
                           const uint8_t* lut, uint32_t epd_width);
typedef struct { lut_build_func_t build_func; lut_func_t lookup_func; } LutFunctionPair;
```

两套实现签名一致，因此白推接入失败不是 ABI 问题。

## 2. LUT 表布局

| 维度 | epdiy（pico_nano） | CloudZao | 结论 |
|---|---|---|---|
| 表单元 | `[16 from][4 packed]` 共 64 B/相（1K 表） | 同为 16×4 B（1K），64K 表为 256×256 | 布局一致 |
| 索引 | `lut[to*16 + from]`（4bpp nibble 打包） | 同 | 待核对位序 |
| 相数 | `EpdWaveformPhases.phases` | 同 | 一致 |
| 相位时长 | 可选 `phase_times` | 本机表 `phase_times=NULL` | 一致（仅相数） |

## 3. find_lut_functions 支持组合（CloudZao 实测源码）

| mode packing | lut_size | build_func | 备注 |
|---|---|---|---|
| 1PPB_DIFFERENCE | 1K | `build_changed_1ppB_lut_S3_VE_1k`（带 SKIP）/ `build_gl16_...` / `build_keep_black_...` / `build_1ppB_lut_S3_VE_1k` | 走 S3 向量路径 `calc_epd_input_1ppB_1k_S3_VE` |
| 1PPB_DIFFERENCE | 64K | 对应 64K 版本 | 非向量路径 |
| 2PPB | 64K | `build_2ppB_lut_64k*` | 本机未使用 |

pico_nano 的 ripple 期望对 **1PPB + 1K** 组合按相位重放，该组合**存在**，因此表能生成。

## 4. 相位重放（白推核心，待核对）

pico_nano：

```c
int phase = frame - b * PN_DEVICE_RIPPLE_STEP;      // 按带错相
active.build(active.tables[b], active.source, phase);
```

需要回答的关键问题（M2 前必须确认）：

1. CloudZao 的 `build_*_lut(...)` 第三个参数 `frame` 的语义是“第几相”还是“时间片索引”？
2. 对同一 `phases`，`frame` 递增时表内容是否单调推进（即是否可任意取相）？
3. `EPD_DRAW_EMPTY_LINE_QUEUE` / underrun 检测是否依赖“相必须顺序执行”？

> 若 1/2 的答案是“不可任意取相”（表内隐含累积状态），则白推必须改为驱动内部按带顺序推进，而不能在应用层重放。

## 5. 行缓冲格式

| 维度 | epdiy | CloudZao | 结论 |
|---|---|---|---|
| 帧缓冲 | 4bpp，stride = width/2 | 同 | 一致 |
| difference 缓冲 | 1PPB 打包（`uint32_t` 含 16 像素） | 1PPB（`MODE_PACKING_1PPB_DIFFERENCE`） | 待核对像素位序 |
| lookup 输入 | `const uint32_t *line` | 同 | 一致 |

## 6. 结论与 M2 前置条件

- 表布局与函数签名一致 → **技术上可行**
- 唯一致命未知：**`frame` 语义与相位是否可乱序取用**（第 4 节）
- M2 第一步不是改代码，而是**写一个离线验证**：对同一波形取 frame=0..N，导出表内容，检查是否为“单调推进”的相位序列

## 7. 离线验证方法（建议）

1. 在 PC 上把 `build_*_lut` 抽成独立 C 文件（不含 ESP 依赖）
2. 对 GL16 波形逐 frame 生成 64 B 表，打印成 hex
3. 观察：每帧是否只驱动“该相的像素”，还是整段驱动序列
4. 若确认可乱序 → 直接在应用层重放即可；否则在驱动内部实现按相推进

## 8. M1 结论（已核实）

`build_*_lut(lut, phases, frame)` 的实现为：

```c
uint8_t data[16][4];
changed_only_phase(data, phases, frame, false);   // 只取第 frame 相
EpdWaveformPhases phase = *phases;
phase.luts = (const uint8_t*)data;
build_1ppB_lut_S3_VE_1k(lut, &phase, 0);
```

即：

- `frame` = **相序号**
- 每次调用**独立无状态**，可任意取相
- 因此 LUT 生成层面**完全可复用**，不需要移植 epdiy 的 LUT 代码

## 9. 真正的阻塞点：驱动执行模型

| 模型 | epdiy（原生） | CloudZao（本机） |
|---|---|---|
| 一次刷新执行 | **一相** | **整段波形序列**（0..N 一次跑完） |
| 相位由谁推进 | 应用层 ripple 引擎逐 tick 推进 | 驱动内部状态机 |

白推要求“每次只跑一相、由应用逐相推进”。用单相表去驱动整段扫描，
每个相都会被当成最后一相执行 → **花屏**（已两次复现）。

## 10. M2 目标（修正后）

不是移植 LUT，而是给驱动增加“**单相执行**”能力：

1. 在扫描函数定位“按相循环”的位置
2. 新增可选参数/开关：只执行指定相（默认行为保持不变）
3. 用单相表 + `rip_sel>0` 验证不花屏
4. 通过后由 ripple 引擎接管相位推进

## 11. 风险评估

- 改动集中在扫描循环，默认路径不受影响 → 可回退
- 若驱动内部对“相”有隐式假设（如每相都重载行数据），需一并核对
