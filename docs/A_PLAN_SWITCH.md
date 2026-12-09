# A 方案切换手册（CloudZao 干净驱动 + pico_nano 效果层）

> 生成时间：2026-12-07
> 分支：`a-plan`    基座：CloudZao v2.0.86（提交 2742932）

## 1. 目标与原则

- 驱动层：**CloudZao v2.0.86 原样**，仅加最小补丁（P1–P7），每个补丁有位置/原因/复审。
- 效果层：**pico_nano 1.2.7 原样**（`pn_main`/`pn_scan`/`pn_display` 不改 UI 与档位语义）。
- 适配层：新建 `components/pn_epd_cloudzao/adapter/`，1:1 语义、无空桩、注释标 `pn:`/`czao:` 行号。
- 纪律：写前清单 → 写 → 逐字复审 → 编译 0 错 0 警 → 刷机验证参数。

## 2. 已完成

| 项 | 内容 | 提交 |
|---|---|---|
| 基座导入 | 61 文件，SHA256 与 CloudZao 源一致 | 51bccd1 |
| P3 | rotation → `EPD_ROT_PORTRAIT`（`epd_panel.c:37,52`） | 51bccd1 |
| P1 | 去掉 `MODE_SKIP_UNCHANGED`（`highlevel.c:247`） | 51bccd1 |
| P2 | 实现 `epd_hl_update_area_full`（`highlevel.c:322` + 头文件） | 5e40b7f |
| P4 | `lcd_driver.h` 新增 `line_end`；`lcd_driver.c:1121` 优先使用 | 2e6d4de |
| P5 | `lcd_set_phase_diff_hook`（`render_lcd.c:177-186`，调用点 216/252） | 918534a |
| 适配 C2/C4 | `epd_hl_animate_hook` + `epd_set_phase_limit`（`adapter/pico_hl_ext.c`） | f0e0d61 |
| 适配 B6 | `pico_adapter_fill_lcd_config`（`adapter/pico_lcd_config.c`） | d6931af |
| 目录镜像 | `boards/common/display/epdiy/` + 支撑目录（i2c/sdmmc/infra/pca9555） | 4284fe0 / d7bcc0f |
| CMake | 依赖 `esp_driver_gpio/rmt/i2c/adc`, `hal`, `esp_hal_lcd`, `esp_hal_i2s`, `esp_lcd`, `sdmmc`, `fatfs` | a62b784 |

## 3. 剩余工作（按顺序）

### 3.1 删除旧实验调用（3 处）
- `components/pn_board_shim/pn_board_init.c:70`  `epd_set_diff_8bpp(false);`
- `components/pn_board_shim/pn_board_init.c:147` `epd_set_diff_8bpp(false);`
- `components/pn_board_shim/pn_board_init.c:143` `epd_set_leading_skip(false);`
理由：CloudZao 无 8bpp 差分与 leading-skip；这两个实验在新架构下不存在。

### 3.2 新增两个驱动 setter（P6/P7）
- **P6** `epd_lcd_set_prefill_lines(int)` + `int epd_lcd_prefill_lines(void)`
  - 位置：`output_lcd/render_lcd.c`（若 prefill 变量在 render 上下文，则需新增字段）
  - 语义来源：`pn_epd/render_lcd.c:123-130`
- **P7** `epd_lcd_set_line_timing(const LcdLineTiming_t*)`
  - 位置：`output_lcd/lcd_driver.c`
  - 语义：写入 P4 的 `line_end`/`le_high_time`/`line_front_porch` 并重建行几何
  - 语义来源：`read_pico_epd_timing.c:71-75`（apply_lcd）

### 3.3 切换构建归属
- `components/pn_board_shim/CMakeLists.txt`：`REQUIRES` 由 `pn_epd` 改为 `pn_epd_cloudzao`
- 根 `CMakeLists.txt` / `main` 组件：移除对 `pn_epd` 的依赖（保留代码作参考）
- 确认无重复符号（`epd_*` 只来自 cloudzao 库）

### 3.4 修调用点
| 调用点 | 处理 |
|---|---|
| `pn_board_init.c:155-161` prefill 相关 | 用 P6 的 getter |
| `pn_epd_timing.c:86` line timing | 用 P7 setter |
| `pn_epd_timing.c:157` prefill | 用 P6 的 setter |

### 3.5 编译与验证
1. `idf.py build` 0 错误 0 警告
2. `riscv32-esp-elf-nm build/pico_nano.elf` 验证：`epd_hl_update_area_full`、`lcd_set_phase_diff_hook`、`epd_set_phase_limit`、`epd_lcd_set_line_timing` 来自 `libpn_epd_cloudzao.a`
3. 刷机后日志确认：`rotation=PORTRAIT`、`line width`、`prefill`、波形相数
4. 逐字复审：新文件 vs `pn_epd` 与 CloudZao 两处源码逐行对照，输出差异表

## 4. API 缺口对照（19 处调用）

| API | CloudZao | 处理 |
|---|---|---|
| `epd_set_vcom` | ✅ | 直接用 |
| `epd_set_lcd_pixel_clock_MHz` | ✅ | 直接用 |
| `epd_lcd_get_display_lines` | ✅ | 直接用 |
| `epd_hl_get_framebuffer` | ✅ | 直接用 |
| `epd_get_display` | ✅ | 直接用 |
| `epd_set_diff_8bpp` | ❌ | 删调用（CloudZao 无 8bpp 差分） |
| `epd_set_leading_skip` | ❌ | 删调用（不启用；如需启用另做 96 行移植） |
| `epd_lcd_prefill_lines` | ❌ | P6 getter |
| `epd_lcd_set_prefill_lines` | ❌ | P6 setter |
| `epd_lcd_set_line_timing` | ❌ | P7 setter |
| `epd_hl_animate_hook` / `epd_set_phase_limit` | ❌ | 已由 `adapter/pico_hl_ext.c` 实现 |

## 5. 关键设计决定

| # | 决定 | 理由 |
|---|---|---|
| D1 | rotation = PORTRAIT | pico_nano 引擎按 684×1216 逻辑坐标构造 `EpdRect` |
| D2 | `update_area_full` 尊重 area | pico_nano 原语义；整屏会闪/慢 |
| D3 | 开机像素钟 24 MHz（待实测确认） | 8bit 数据窗 12.7µs 合规；20MHz 为 16bit 参数 |
| D4 | 保留 `PN_REFRESH_*` 档位语义 | 用户要求效果外观不变 |

## 6. 回归风险清单

| 风险 | 缓解 |
|---|---|
| 切换后白屏 | 保留 `master` 分支与 `build/pico_nano.bin` 旧固件 |
| 水波纹消失 | P5 钩子 + C2 animate_hook 已就绪 |
| 残影仍在 | P1 去掉 SKIP_UNCHANGED 后白底参与驱动；若仍残影，检查波形表白推格 |
| 双驱动符号冲突 | 切换后旧 `pn_epd` 必须移出构建 |

---

## 7. 切换踩坑记录（2026-12-07 实测）

### 7.1 链接期重复符号
把 `pn_board_shim` 的 REQUIRES 改成 `pn_epd_cloudzao` 后，链接报：

```
multiple definition of `my_waveform_fast' / `my_waveform_init' / `my_waveform_gray8' ...
```

原因：旧 `components/pn_epd` 与新 `components/pn_epd_cloudzao` **同时链接**，两者都导出 `my_waveform_*`。
处理：必须先把旧 `pn_epd` 移出 `components/`（IDF 只构建 `components/` 下的组件）。

### 7.2 旧驱动的"隐藏依赖"
移出旧驱动后，`pn_board_shim` 立刻报缺头文件：

```
fatal error: touch_input.h: No such file or directory
```

说明旧 `pn_epd` 不只是"驱动"，还承担了：
- `touch_input.h/.c`（触摸）
- 其它被 shim 直接 include 的文件

**教训：切换前必须先盘点旧组件对外提供的所有头文件，不只驱动 API。**

### 7.3 同名文件冲突
从 CloudZao 复制触摸文件时，仓库里有**两份同名的 `touch_input.c/h`**：

```
main/boards/common/input/touch/cst816s/touch_input.*
main/boards/common/input/touch/ft6336u/touch_input.*
```

复制到同一目录会互相覆盖。本板是 **FT6336U**，只能取 `ft6336u` 那份，并补齐 `boards/common/input/input.h`。

### 7.4 回退方式（已验证）
切换失败时，恢复基线只需：

```powershell
Move-Item 'D:\deepseek\_archive_pn_epd\pn_epd' 'components\pn_epd'
# 还原 4 处 CMakeLists 的组件名
# git checkout <适配前提交> -- components/pn_board_shim/pn_epd_timing.c
```

### 7.5 下次的正确顺序（修订 §3.3）
1. 盘点旧 `pn_epd` 被外部 include 的所有头文件（`grep -r '#include' components/pn_board_shim`）
2. 在新组件里补齐这些文件（注意同名冲突，选 ft6336u）
3. 处理 waveform 符号重复（旧组件移出构建）
4. 最后才改 REQUIRES 并编译

### 7.6 根 CMakeLists 注意
`CMakeLists.txt:34-37` 的 `foreach(... epdiy pn_epd)` 列表**括号不可丢**（字符串替换时误删过一次，导致 "Parse error / Function missing ending )"）。

### 7.7 include 路径撞车（下一次切换的首要风险）

旧 `pn_epd` 与新 `pn_epd_cloudzao` **都暴露同一相对路径**：

```
boards/common/display/epdiy/...
```

而 `components/epdiy/include/*.h` 正是按该相对路径转发：

```c
// components/epdiy/include/epdiy.h
#include "boards/common/display/epdiy/epdiy.h"
```

编译时按组件 include 顺序二选一，**可能静默用错驱动**（编译通过、行为错误），比缺头文件更危险。

**修订后的切换步骤：**

1. 给新组件 include 根改名（例如 `cloudzao/boards/common/display/epdiy/`），消除路径歧义
2. 把 `components/epdiy/include/*.h` 的转发目标改到新路径
3. 复制 `touch_input.h/.c`（**ft6336u 版**，见 7.3）+ `sc7a20h.h` 到新组件
4. 移出旧 `pn_epd`
5. 编译 → 处理 waveform 等重复符号（见 7.1）

**旧驱动依赖清点结果（27 处引用，已分类）：**

| 类别 | 头文件 | 新组件状态 |
|---|---|---|
| 驱动公共 | epdiy.h / epd_highlevel.h / epd_display.h / epd_panel.h / epd_board.h / output_lcd/render_lcd.h / output_common/lut.h | ✅ 已有（同名路径） |
| 板级公共 | tps65185.h / shared_i2c_bus.h / pca9555.h | ✅ 已复制 |
| 旧驱动独有 | **touch_input.h / sc7a20h.h** | ❌ 需补 |
| 转发层 | components/epdiy/include/*.h | ⚠️ 需改指新路径 |
