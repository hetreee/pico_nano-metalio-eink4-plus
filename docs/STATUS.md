# pn_port 进度（截至 2026-12-02 15:00）

## 已完成

### M0 工程骨架 ✅
- 路径：`D:\deepseek\pn_port\`（`main/` `components/pn_epd` `components/pn_edc` `docs/` `tools/`）
- 编译：零警告（IDF 全程 `-Werror`），固件 **277,120 B**（限 5 MB）
- 构建命令：见 `FRAMEWORK.md`；环境变量同旧工程（IDF 6.1.1 + riscv32 gcc）

### M1 点屏 + 灰阶 ✅
| 验收项 | 实测 |
|---|---|
| 面板身份 | `E0470A14-AF 34Pin VCOM=-1290mV` |
| 7 张波形表 CRC | `bad=0 all ok` |
| from_white 全刷 | **608 ms** |
| 16 级灰阶 | **602 ms**，竖条方向正确（左亮右暗） |
| 心跳 | `alive heap=15.4 MB` |

### M2 双门限策略 ✅（白推未做）
- `partials_per_full = 24`（CloudZao）
- 真机验证：`partials 0→24` 后第 25 次自动升级全刷、计数清零、`fail=0`
- 日志证据：
  ```
  partial 24  partials=24 full=1
  partial 25  partials=0  full=2
  M2 policy test done: partials=4 full=2 fail=0
  ```

## 待办（按优先级）

| # | 项 | 方案 | 验收 |
|---|---|---|---|
| 1 | **白推（pico_nano 15→15）** | LUT 级：把 (to=15, from=15) 的动作由 HOLD 改为 ERASE，在 `prepare_context_for_next_frame` 构表后覆盖该条目 | 连续局刷 30 次后白底不发灰 |
| 2 | 局部刷新粒度 | mogo 行+列 dirty（替换当前整屏 area） | 小改动只刷对应行 |
| 3 | 翻页三风格（M3） | pico_nano `pn_turn` 骨架 + 压缩包逐列三拍参数 + mogo dirty | CRISP 无闪 ≤800 ms；FAST ≤500 ms；RIPPLE 观感通过 |
| 4 | 阅读链路（M4） | pico_nano `pn_reader` 接入 | 20 MB EPUB 打开 ≤3 s |

## 关键常量（本机实测，勿改）

| 项 | 值 |
|---|---|
| 面板 | E0470A14-AF，原生 1216×684，UI 684×1216 |
| 帧缓冲 | 4bpp，stride 608，415,872 B；偶像素 = 低半字节 |
| VCOM | −1290 mV（当前硬编码 `VCOM_MV 1290`） |
| 相时 | ≈12.6 ms（48 相 608 ms） |
| 局刷→全刷 | 24 次 |
| 控制台 | USB-Serial/JTAG（UART0 无输出） |

## 代码规范（每次写码必守）

单职责、具名常量、无死代码、零警告；**写→复审①逻辑→修正→复审②编译→修正→复审③需求对照→通过**，直至连续一轮无问题。


---

## M4 进展（2026-12-02 15:30）

### 已抽取的 pico_nano 组件（22 个，2558 文件）

pn_core pn_text pn_storage pn_font pn_format pn_image pn_display pn_qr
 pn_library pn_widgets pn_reader pn_personalization pn_transfer pn_ui pn_update
 pn_cjson pn_littlefs pn_zlib pn_expat pn_freetype pn_jpeg pn_spng

未抽取（将由我们自己替换）：epdiy / e0470_epaper_waveform / read_pico / read_pico_pmu

### 集成缝（关键发现）

pn_display 只做**缓冲与任务调度**，不碰扫描/波形；扫描由外部实现。
其档位与我们已有实现一一对应：

| pn_refresh_t | 我们的实现 | 实测 |
|---|---|---|
| PN_REFRESH_GC16 | MODE_GC16 全刷 | 608 ms |
| PN_REFRESH_GL16 | MODE_GL16 全刷 | 603 ms |
| PN_REFRESH_DU | MODE_DU | 273 ms |
| PN_REFRESH_CRISP | GL16 + 白推 | 602 ms |
| PN_REFRESH_FAST_TURN | DU 20 相 | 273 ms |
| PN_REFRESH_RIPPLE | 20 相 + 3 段数据 | 248 ms |

### 下一步（严格顺序）

1. 找出 pn_display 的消费者 API（谁取 job、谁负责扫描），确认要实现的函数签名；
2. 新建 components/pn_scan/：profile→epdiy 模式映射 + 帧提交（约 150 行），复用 M3 三风格代码；
3. 让 pn_reader 编译通过（UI 依赖用空实现顶住），再逐步接真实渲染；
4. 验收：20 MB EPUB 打开 ≤3 s、翻页 ≤600 ms。
