# 自研 EPD 相位引擎设计（阶段 2）

目标：在 CloudZao RISC-V 驱动之上，用**底层实现**复现并超越 pico_nano 的
「波形相位 + 逐行 LUT + 扫描时序」三者协同，不采用应用层近似。

---

## 一、现有能力盘点（已核实）

| 能力 | 位置 | 说明 |
|---|---|---|
| `epd_set_phase_limit(n)` | `render.c` | 限制每次刷新执行的相数；**设为 1 = 单相执行** |
| `epd_set_phase_lut_override(idx)` | `render.c` | 强制本次用第 idx 相的表；与上者组合 = **逐相驱动** |
| 逐行查找 | `render_lcd.c` | 扫描线程**逐行**调用 `lut_lookup_func(line, out, lut, width)` |
| 1K 转换表 | `lut.c: build_*_1ppB_lut_*` | 1024 B，索引 `(to<<4)|from`，已验证正确 |
| 差分缓冲 | `highlevel.c` | 1 字节/像素 `(to<<4)|from`，全保真 |
| GDMA 预取 | `output_lcd/lcd_driver.c` | prefill 192 行，防 underrun |

**结论**：所需三个要素的底层接口都已存在，缺的是**把它们按相位组织起来的调度层**。

---

## 二、引擎设计

```
┌──────────────────────────────────────────────────────────┐
│ epd_phase_engine (新文件, 默认关闭)                       │
│                                                           │
│  1) phase 循环                                             │
│     for p in 0..N-1:                                      │
│         epd_set_phase_lut_override(p)                     │
│         epd_set_phase_limit(1)                            │
│         epd_hl_update_area(area)   ← 只驱动第 p 相         │
│                                                           │
│  2) band 映射（波纹）                                      │
│     行 r 的表 = tables[(r / band_h) 的相位偏移]            │
│     通过 lookup 内按行偏移选表（需传入缓冲基址）            │
│                                                           │
│  3) 白推                                                     │
│     两段相位序列：先「全部 to=白」相，再「目标内容」相       │
└──────────────────────────────────────────────────────────┘
```

### 2.1 相位推进（核心）

- 每次 `update_area` 只跑 1 相（`phase_limit=1`），扫描时序由驱动原有机制保证（预取/underrun 保护不变）
- 相数 N 由波形决定（GL16 37/48 相、GC16 48 相）
- 每相之间留出 `vTaskDelay(1)` 或扫描完成信号，避免行队列堆积

### 2.2 逐行 LUT（band 映射）

- lookup 函数签名不含行号，但 `line` 指针指向 `state->difference_fb` 内某行
- 新增驱动全局：`epd_band_base`（difference 基址）、`epd_band_stride`（行宽）
- lookup 内：`row = (line - base) / stride`，`table = band_tables[row / band_h]`
- band 表预生成于 PSRAM（每 band 1024 B）

### 2.3 扫描时序

- 复用现有 GDMA + prefill 192 行
- 相位切换点在**行队列排空**之后（用 `epd_hl_update_area` 的返回即表示一相完成）
- 不新增线程，避免栈/优先级问题（今日多次崩溃源于此）

---

## 三、对外 API（默认关闭，设置项显式开启）

```c
/* 初始化 band 表（PSRAM） */
pn_status_t epd_engine_init(int bands);

/* 整屏逐相刷新（白推/灰阶过渡） */
pn_status_t epd_engine_refresh_phased(EpdRect area, int phases);

/* 波纹：按 band 逐相推进 */
pn_status_t epd_engine_refresh_ripple(EpdRect area, int bands, int phases);

/* 关闭/释放 */
void epd_engine_release(void);
```

---

## 四、验收标准（硬指标）

| 项 | 标准 |
|---|---|
| 白推 | 退出阅读后**无旧内容残留** |
| 波纹 | 翻页可见 8 条带自左向右推进，**无花屏** |
| 灰阶 | 4 级过渡自然，无跳变 |
| 稳定性 | 连续翻 50 页不崩、不掉 COM |
| 性能 | 单页刷新 ≤ 现有时间的 1.5 倍 |
| 回退 | 关闭开关后与原驱动行为完全一致 |

---

## 五、实施顺序（每步可验证）

| 步骤 | 内容 | 验证 |
|---|---|---|
| S1 | 新增 `epd_engine.c`（空实现 + API），编译通过、默认不启用 | 设备行为不变 |
| S2 | 实现“逐相刷新整屏”（`phase_limit=1` + override p） | 单相可见渐变，不花屏 |
| S3 | 接到白推：退出阅读时逐相推白 + 内容 | 残留消失 |
| S4 | 实现 band 映射 + 波纹 | 波纹可见 |
| S5 | 参数调优（相数/band 数/延迟） | 观感达标 |

---

## 六、风险与已知教训

| 风险 | 对策 |
|---|---|
| 单相执行时行队列空转 → underrun | 复用现有预取；若失败回退多相 |
| band 表内存（8×1KB） | 放 PSRAM |
| 相位切换开销 | 每相一次 `update_area`（约 0.2s），8 相 ≈1.6s，可接受 |
| 历史崩溃点 | 不在扫描线程内加日志/分配；不在 `present_panel` 加分支 |

---

## 七、实施状态（2026-12-05）

| 步骤 | 内容 | 提交 | 状态 |
|---|---|---|---|
| S1 | 引擎骨架 + band 表分配 | ad4fb55 | ✅ 编译通过 |
| S2 | 逐相整屏刷新 | 5888f14 | ✅ 编译通过 |
| S3 | 退出阅读 → 逐相 48 相 | 594ad84 | ✅ 编译通过（默认关闭） |
| S4 | 分层逐相波纹 | 22bd69e | ✅ 编译通过（默认关闭） |
| S5 | 水波纹档位接入 | e1b94b8 | ✅ 编译通过（默认关闭） |

### 待设备验证

- 设备当前运行官方 PinkOS，我们的构建未在设备上
- 一条命令验证：pwsh -File tools/flash_verify.ps1
- 验证项：1.2.7 UI 正常、触摸正常、无重启

### 后续（S6+）

| 步骤 | 内容 |
|---|---|
| S6 | 驱动级 band 表 + 逐行选表（更细腻的波纹） |
| S7 | 打开引擎开关，验证白推/波纹 |
| S8 | 参数调优（相数、band 数、相位步长） |
