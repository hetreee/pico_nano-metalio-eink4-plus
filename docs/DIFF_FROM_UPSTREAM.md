# pico_nano × Metalio E-INK 4.7 Plus：接手手册与上游差异详解

> 仓库：`D:\deepseek\pico_nano-metalio-eink4-plus`（单提交 `0e7d9c4`，pico_nano **v1.3.6** 同步后的最终版）
> 上游：`D:\deepseek\pn127`（pico_nano v1.2.7，`9cf02b0`）、`D:\deepseek\pn136`（v1.3.6 部分文件，`d0750cf`）
> 本文只写**当前仓库的事实**，每个结论附 `文件:行`。行号对应提交 `0e7d9c4`；若后续合并漂移，请以符号名（函数/宏）为锚点重新定位。

**目录**

- 一、接手必读：1 项目速览 · 2 代码地图 · 3 构建环境 · 4 烧录与下载模式 · 5 调试方法
- 二、差异详解：6 口径与约定 · 7 仓库拓扑 · 8 显示驱动 · 9 硬件与板级参数 · 10 应用层差异 · 11 功能级差异 · 12 参数总表
- 三、维护：13 同步上游手册 · 14 回归清单 · 15 已知坑与限制 · 16 附录

---

# 一、接手必读

## 1. 项目速览

### 1.1 这是什么

把开源阅读器 **[pico_nano](https://github.com/windssea/pico_nano) v1.3.6** 完整移植到「无名 Metalio E-INK 4.7 Plus」硬件上：保留 pico_nano 的全部界面、设置、阅读与显示效果，把**显示驱动**换成 CloudZao 的 S31 分支，把**板级/电源/触摸/按键**换成自研 `pn_board_shim`。

| 维度 | 事实 | 证据 |
|---|---|---|
| 产品版本 | `PN_PRODUCT_VERSION "1.3.6"` | `components/pn_core/include/pn_brand.h:10` |
| 设备型号 | `PN_DEVICE_MODEL "Metalio-E-INK4-Plus-ESP32S31"` | `pn_brand.h:13` |
| 主控 | ESP32-S31（RISC-V），16 MB Flash + 16 MB octal PSRAM | `README.md:22`、`sdkconfig.defaults:2-8` |
| 面板 | E0470A14-AF，**物理 1216×684**，8-bit 并口，16 灰阶 | `config.h:8-9`、`:23-30`、`:128` |
| 逻辑方向 | **竖屏 684×1216**（板级帧：逻辑 (x,y)→板行 683−x、半字节列 y） | `config.h:8-9`、`device_frame.h:7-9` |
| 框架 | ESP-IDF **v6.1.1**（其他版本 CMake 直接 FATAL_ERROR） | `README.md:11`、`CMakeLists.txt:40-42` |
| 固件入口 | `app_main()` → `components/pn_main/app_main.c:5793` | 同 |
| 应用分区 | `ota_0 @0x20000`、`ota_1 @0x620000`，各 **6 MB** | `partitions.csv` |
| 当前二进制 | `pico_nano.bin ≈ 0x570530`（app 分区余量 `0x8fad0`，约 9%） | `our_patches/phase6_backup/phase6_report.md:198` |

### 1.2 已实现的能力（可对外说）

| 能力 | 说明 | 证据 |
|---|---|---|
| 四档翻页 | 直接 / 高清（48 相）/ 水波纹 / 极速（DU 8 相） | `app_main.c:791-1124`、`docs/TODO_PERF.md:10` |
| 周期清残影 | 6/14/24 页（按刷新档位）+ 清理前一轮擦白 | `app_main.c:772-778`、`:869-872` |
| 菜单保洁 | 每 4 次呼出整屏 GC16 | `app_main.c:710` |
| 状态栏自动重绘 | 时间/电量/充电分钟级自动更新（2 s/10 s 采样） | `app_main.c:5510-5516`、`:5755-5763` |
| 前光 | 冷/暖独立 0–100%（5% 步进，物理上限 10% 占空比），带设置页 | `pn_frontlight.c`、`pn_settings_ui.c:35` |
| 输入 | 屏下三键（左=确认/菜单）+ 音量键翻页 + 触摸手势 | `pn_key.c:21`、`pn_volkey.c` |
| 电源 | 短按锁屏/唤醒；8 s 长按 → 反色闪屏 + 关机脉冲 | `app_main.c:5276-5335` |
| USB | U 盘模式（ANA_SW GPIO36 切换）+ USB-Serial-JTAG 控制台 | `device_usb_board.c:47-119` |
| 阅读 | TXT/EPUB、竖排、分页、进度、字体回退链、书架 16 槽、目录 2×4 分页 | `README.md:70-78` |
| EPUB 容错 | 缺失资源/无 identifier/大小写不一致均可打开 | `pn_epub.c:100-109`、`:280-284` |

### 1.3 当前状态：可用，但有已知缺口

| 状态 | 项 | 证据 |
|---|---|---|
| ✅ 可用 | 显示、翻页、水波纹、菜单、状态栏、前光、三键、音量键、锁屏/唤醒、USB 传输、EPUB 打开 | 实机（历史）验证；`README.md:70-78` |
| ⚠️ 未启用 | **BLE 翻页器**（上游 v1.3.6 主打功能，本仓只保留桥接） | `pn_ble_turner/CMakeLists.txt:15`、§11.9 |
| ✅ 已定位 | 自动跳首页：USB 串口连接复位(0x17)，纯电池不复现，非固件问题 | `docs/PORT_FIXES.md:53` |
| ⚠️ 性能债 | 每相比理论慢 1.9 ms → 每页慢约 70 ms | `docs/TODO_PERF.md:11` |
| ⚠️ 未做 | 触摸低功耗（空实现）、体感翻页（SC7A20H 未接）、OTA 缺公钥 | `docs/PORT_FIXES.md:49-52` |
| ❌ 无保障 | **没有 CI、没有单测、没移植上游 `tests/` 与 `simulator/`** | 见 §15.4 |

---

## 2. 代码地图

### 2.1 顶层

```
pico_nano-metalio-eink4-plus/
├─ CMakeLists.txt          # 根构建：版本来自 pn_brand.h、MINIMAL_BUILD、热路径 -O2、BLE 开关（默认关）
├─ partitions.csv          # nvs/otadata/phy_init/ota_0/ota_1/data/assets/wallpaper
├─ sdkconfig.defaults      # 16MB flash、octal PSRAM 200MHz、USB-Serial-JTAG 控制台、WDT panic、TinyUSB MSC
├─ sdkconfig.ble-turner    # BLE 构建叠加层（**本仓默认不叠加**）
├─ dependencies.lock
├─ assets/                 # 13 个资源子目录（bookshelf/fonts/image/games/transfer/partition…）
├─ components/             # 30 个组件（见 2.2）
├─ docs/                   # 18 份文档（本文件 + 移植/性能/LUT/波形记录）
├─ main/                   # ⚠️ 残留空壳（SRCS ""，只 REQUIRES pn_main），见 §15.5
└─ tools/                  # 260 个脚本：构建、刷机、抓日志、资源生成、移植期一次性补丁
```

### 2.2 `components/` 逐项（30 个）

**显示与板级（4 个，全部是本机移植的核心）**

| 组件 | 职责 | 入口/关键文件 | 上游有无 |
|---|---|---|---|
| `pn_epd_cloudzao` | **显示驱动真身**（CloudZao S31）+ 板级配置 `config.h` | `cloudzao/boards/common/display/epdiy/epd_panel.c`（`EpdPanel_Init`）、`panel/epd_board_adapter.c`、`output_lcd/`、`output_common/`、`config.h` | 无（上游用 Xtensa epdiy） |
| `epdiy` | 3 行转发壳 + 兼容函数，让 `#include "epdiy.h"` 不必改 | `CMakeLists.txt:5`（`REQUIRES pn_epd_cloudzao`）、`pn_epd_compat.c` | 上游是完整 35 文件 |
| `pn_board_shim` | 上游 `read_pico*` API 的 S31 实现：板级 bring-up、TPS/TCA、PMU 后端（PCF8563/BQ27220/CX25601N）、触摸/盖板键、音量键、前光、电源保持、行时序 | `pn_board_init.c`（`read_pico_init`/`pn_board_preinit`）、`pn_epd_timing.c`、`pn_pmu_native.c`、`tps65185.c`、`tca9555.c`、`pn_volkey.c`、`pn_frontlight.c`、`pn_power_hold.c` | 无（拆成 7 个组件） |
| `e0470_epaper_waveform` | mindreset 的 E0470 波形表（GC16 36/GL16 37/DU 20 + 48 相全表 + 8 灰 + 跟随 DU） | `e0470_epaper_waveform.c`、`include/e0470_epaper_waveform.h` | 有（逐字节相同） |

**产品层（1 个）**

| 组件 | 职责 | 入口 |
|---|---|---|
| `pn_main` | 把上游 `main/*` 搬进组件：主循环、刷新决策 `present_panel()`、输入、睡眠、USB、OTA、传输、状态栏 | `app_main.c:5793`（`app_main`）、`:791`（`present_panel`）、`device_async.c`、`device_sleep.c`、`device_usb_board.c`、`device_ripple.c`、`device_wave.c`、`device_hband.c` |

**应用/UI/内容（13 个）**

| 组件 | 职责 |
|---|---|
| `pn_core` | 基础类型、内存池/缓存、profile、品牌宏（`pn_brand.h`） |
| `pn_display` | 刷新/帧呈现抽象 + 跟随（`pn_follow.c`）、水波纹几何（`pn_ripple.c`）、调度（`pn_scheduler.c`） |
| `pn_ui` | UI 引擎与三键（`pn_key.c`）、帧（`pn_frame.c`）、轻触（`pn_tap.c`）、测试台（`pn_test_console.c`） |
| `pn_widgets` | 控件库（列表、页签、键盘、焦点、图标、加载动画、拼音输入法） |
| `pn_text` | 排版（`pn_layout.c`）、文本流、GBK 表 |
| `pn_font` | FreeType 封装 + **压缩字体块缓存**（`pn_font_zbank.c`）+ 回退链（`pn_font_chain.c`） |
| `pn_freetype` | FreeType 2.14.3（vendor，747 文件） |
| `pn_format` | EPUB/TXT 解析、ZIP、XHTML、StarDict、目录（**EPUB 容错的真正实现**） |
| `pn_reader` | 阅读器（TXT/EPUB、竖排、分页、进度、书签、脚注、字典、跳转） |
| `pn_library` | 书库、封面、目录分页、游戏（数独/扫雷/数织/象棋/华容道/围棋/纸牌） |
| `pn_personalization` | 设置 V2、排版面板、壁纸、字体管理、状态栏、阅读侧栏 |
| `pn_storage` | LittleFS journal（A/B 槽 + CRC32）与各偏好（style/light_prefs/ble_prefs/home_prefs…） |
| `pn_transfer` | 传输协议、上传、校验 |

**图像与三方（12 个）**

| 组件 | 职责 |
|---|---|
| `pn_image` | PNG/JPEG 解码器封装、内置书架图 |
| `pn_jpeg` | libjpeg-turbo（vendor，640 文件） |
| `pn_spng` | spng（vendor，264 文件） |
| `pn_qr` | 二维码（qrcodegen） |
| `pn_zlib` | zlib（vendor，255 文件） |
| `pn_expat` | expat XML（vendor，180 文件） |
| `pn_littlefs` | littlefs + esp_littlefs（vendor，118 文件） |
| `pn_cjson` | cJSON（vendor，4 文件） |
| `pn_update` | OTA（签名校验，公钥当前为空） |
| `pn_ble_turner` | BLE 翻页器：**本仓只编桥接** `pn_ble_turner_bridge.c` |
| `pn_edc`、`pn_scan` | A 方案阶段的板级/扫描中间层；根 `CMakeLists.txt:36` 开 `MINIMAL_BUILD`，`main` 不依赖 → **不进固件** |

### 2.3 `docs/` 与 `tools/`

| 文件 | 用途 |
|---|---|
| `docs/DIFF_FROM_UPSTREAM.md` | **本文件**：接手手册 + 上游差异详解 |
| `docs/PORT_FIXES.md` | 移植期"问题→根因→修复"表（显示/电源/USB/EPUB/清晰度） |
| `docs/TODO_PERF.md` | 性能实测与已排除项（1.9 ms/相、prefill、pclk） |
| `docs/LUT_CONTRACT.md`、`docs/RIPPLE_PORT.md`、`docs/EPD_PHASE_ENGINE.md` | 驱动/LUT/水波纹移植过程与结论 |
| `docs/CHECKLIST_127.md`、`docs/SYNC_127_DIFF.md` | 与上游 v1.2.7 的组件级对齐记录 |
| `docs/STATUS.md`、`docs/FRAMEWORK.md`、`docs/PORT_PLAN.md`、`docs/MIGRATE_HW.md`、`docs/A_PLAN_SWITCH.md` | 早期阶段记录（历史，勿当现状） |
| `docs/SESSION_FINDINGS.md`、`docs/M4_3_HANDOFF.md`、`docs/HBAND_TURN.md`、`docs/WHITE_PUSH_PROGRESS.md` | 具体问题的排查现场 |
| `tools/dev.py`、`tools/flash_verify.ps1`、`tools/flash_upgrade.py` | 构建/刷机/校验入口 |
| `tools/device_test.py` | 诊断镜像的串口自动测试会话（截图/手势/命令） |
| `tools/build_*.py`、`tools/embed_*.py`、`tools/gen_*.py` | 资源与字体包生成 |
| 其余 `tools/patch_*.py`、`tools/wire_*.py`、`tools/fix_*.py` | **移植期一次性补丁脚本**（历史证据，不是构建步骤） |

---

## 3. 构建环境

### 3.1 版本与工具链

| 项 | 值 | 证据 |
|---|---|---|
| ESP-IDF | **v6.1.1**（其它版本直接 CMake FATAL_ERROR） | `CMakeLists.txt:40-42` |
| 目标芯片 | `esp32s31` | `README.md:99` |
| 工具链 | `riscv32-esp-elf` 15.2.0 | `our_patches/phase6_backup/phase6_report.md:193` |
| Python | IDF venv（`D:\esp\tools\python\v6.1.1\venv`） | `phase6_report.md:179` |
| 构建系统 | CMake + ninja（`MINIMAL_BUILD ON`） | `CMakeLists.txt:36` |

### 3.2 环境变量（不依赖 `export.ps1`）

```powershell
$env:IDF_PATH='D:\esp\v6.1.1\v6.1.1\esp-idf'
$env:IDF_TOOLS_PATH='D:\esp\tools'
$env:IDF_PYTHON_ENV_PATH='D:\esp\tools\python\v6.1.1\venv'
$env:ESP_ROM_ELF_DIR='D:\esp\tools\esp-rom-elfs\20260528'   # 注意：版本号要与你本地 esp-rom-elfs 目录一致
```

- 上面四行是**实测可用**的组合（`phase6_report.md:177-181`）。
- `README.md:84-88` 里写的是 `D:\esp\v6.1.1\esp-idf` 与 `esp-rom-elfs\20241011`，是**另一套示例路径**；两者不可混用，`ESP_ROM_ELF_DIR` 指错会在链接阶段报 ROM elf 找不到。
- 环境变量齐了以后**不需要** `export.ps1`：可以直接

```powershell
& 'D:\esp\tools\ninja\1.12.1\ninja.exe' -C D:\deepseek\pico_nano-metalio-eink4-plus\build
```

（见 `phase6_report.md:181`；适用于"`idf.py`/`export.ps1` 不可用"或只想增量编译的场景。）

### 3.3 构建命令与产物

```powershell
# 常规
idf.py build

# 诊断镜像（多开界面对照/串口自测，PROJECT_VER 加 -diag 后缀）
idf.py -DPN_DIAG_IMAGE=ON build

# BLE 构建（默认关闭，需要显式叠加，见 §13.3）
idf.py -DPN_BLE_TURNER_BUILD=ON -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.ble-turner" build
```

产物：`build/pico_nano.bin`（应用）、`build/bootloader/bootloader.bin`、`build/partition_table/partition-table.bin`、`build/ota_data_initial.bin`。

### 3.4 关键 sdkconfig 项（改动前先看）

| 配置 | 值 | 行 | 影响 |
|---|---|---|---|
| `CONFIG_ESPTOOLPY_FLASHSIZE_16MB` | y | `sdkconfig.defaults:2` | 刷机必须带 `--flash-size 16MB` |
| `CONFIG_SPIRAM_SPEED_200M` | y（octal） | `:5` | 帧缓冲/字体块缓存依赖 PSRAM |
| `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG` | y（UART 控制台关闭） | `:10` | **控制台只有 USB-Serial-JTAG**，UART0 无输出 |
| `CONFIG_COMPILER_OPTIMIZATION_SIZE` | y（热路径组件另加 `-O2`） | `:16`、`CMakeLists.txt:46-52` | 改这里会动性能 |
| `CONFIG_ESPTOOLPY_FLASHFREQ_80M` / `FLASHMODE_DIO` | y / y | `:18`、`:17` | 刷机参数必须一致 |
| `CONFIG_PARTITION_TABLE_CUSTOM` | y（`partitions.csv`） | `:22` | 分区表变更会影响 OTA/升级包 |
| `CONFIG_ESP_MAIN_TASK_STACK_SIZE` | 16384 | `:26` | 阅读器单帧栈 |
| `CONFIG_ESP_TASK_WDT_PANIC` / `TIMEOUT_S=10` | y / 10 | `:39-40` | 卡死会 panic 重启（利于定位） |
| `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY` | y | `:44` | 大静态表（字库/残影账本）落 PSRAM |
| `CONFIG_TINYUSB_MSC_ENABLED` | y | `:53` | U 盘模式 |

### 3.5 常见编译/构建错误与解法

| 现象 | 原因 | 解法 | 证据 |
|---|---|---|---|
| `FATAL_ERROR: pico_nano requires ESP-IDF v6.1` | IDF 版本不是 6.1 | 切回 v6.1.1 | `CMakeLists.txt:40-42` |
| CMake 在 `include($ENV{IDF_PATH}...)` 就失败 | `IDF_PATH` 未设或指向错误目录 | 按 §3.2 设四个变量 | `CMakeLists.txt:34` |
| 链接期找不到 ROM elf | `ESP_ROM_ELF_DIR` 指向的版本目录不存在 | 用你本地 `D:\esp\tools\esp-rom-elfs\<实际版本>` | `phase6_report.md:180` |
| 组件找不到（`pn_edc`/`pn_scan` 未编译） | `MINIMAL_BUILD ON`，只有被 `main` 依赖的组件才进构建 | 这是**预期行为**；要参与就加进 `REQUIRES` | `CMakeLists.txt:36` |
| 升级包报 `Application exceeds the existing OTA slot` | 应用超过 6 MB（`0x600000`） | 减资源/裁剪组件；不要改 OTA 槽大小 | `tools/flash_upgrade.py:27`、`partitions.csv` |
| 改了 `pn_brand.h` 版本号没生效 | 根 CMake 缓存了版本 | 删 `build/CMakeCache.txt` 重配 | `CMakeLists.txt:15-21` |
| 一堆 `-Wmissing-field-initializers` | 结构体大量指定初始化 | 根 CMake 已统一关闭该告警 | `CMakeLists.txt:35` |
| 编译能过但有 3 条既有告警 | 已知，非本次引入 | 见 `phase6_report.md:194-197`（`s_pclk_mhz` 未用、`esp_sleep_get_wakeup_cause` 弃用、Kconfig 重配） | 同 |

---

## 4. 烧录与进入下载模式

### 4.1 硬件前提

| 项 | 事实 | 证据 |
|---|---|---|
| 唯一控制台 | **USB-Serial-JTAG**（UART0 无输出） | `sdkconfig.defaults:10-13`、`docs/STATUS.md:47` |
| 烧录口 | 同一个 USB-C 口（ANA_SW 高 = USJ） | `device_usb_board.c:47-49` |
| BOOT 键 | **GPIO61**（极性由空闲采样确定） | `config.h:87` |
| 电源键 | TCA9555 **P1.7**（不是 GPIO） | `config.h:88` |

### 4.2 进下载模式（三种办法，按成功率排序）

1. **esptool 自动复位**（首选）：`--before default-reset` 会用 USB-Serial-JTAG 的复位序列把 ROM 拉进下载模式。
2. **物理按键**：按住 **BOOT（GPIO61）** 不放 → 短按**电源键**（或重新上电）→ 松开 BOOT。屏幕无反应即已进 ROM 下载模式。
3. **已经在跑固件但 USB 被切成 OTG（U 盘模式）**：先在界面退出 U 盘模式（固件会 `ana_sw_set(true)` 切回 USJ，`device_usb_board.c:108-119`），再按 1/2 操作；否则电脑看到的是 U 盘而不是串口。

### 4.3 烧录命令

```powershell
# 单区刷写（最常用；应用在 0x20000，OTA 槽 6 MB）
esptool --chip esp32s31 --port COMx -b 460800 `
  --before default-reset --after hard-reset `
  write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m `
  0x2000  build\bootloader\bootloader.bin `
  0x8000  build\partition_table\partition-table.bin `
  0xf000  build\ota_data_initial.bin `
  0x20000 build\pico_nano.bin
```

来源：`README.md:98-104`、`tools/flash_verify.ps1:18-24`。

```powershell
# 整片合并镜像（网页刷机 / 一包分发，写入地址 0x0）
esptool --chip esp32s31 merge_bin -o merged.bin `
  --flash_mode dio --flash_size 16MB --flash_freq 80m `
  0x2000 build\bootloader\bootloader.bin `
  0x8000 build\partition_table\partition-table.bin `
  0xf000 build\ota_data_initial.bin `
  0x20000 build\pico_nano.bin
```

来源：`README.md:108-115`。

```powershell
# 保留布局的升级（只写应用 + 必要时清 otadata）
python tools\flash_upgrade.py --port COMx
```

`flash_upgrade.py` 的做法值得记住（`tools/flash_upgrade.py:44-70`）：
① 读回设备分区表并**逐字节**比对包内 `expected-partition-table.bin`，不一致直接拒写；
② 先写**应用**，再（若用过 OTA）清空 otadata，保证中途断电仍能启动旧槽；
③ 用 `--after watchdog-reset` 退出原生 USB 下载模式（不是 `hard-reset`）。

### 4.4 复位原因码（ROM 打印的 `rst:0x..`）

S31 的原始码来自 ROM（`D:\esp\v6.1.1\v6.1.1\esp-idf\components\esp_rom\esp32s31\include\esp32s31\rom\rtc.h` 的 `RESET_REASON`），IDF 再映射成 `esp_reset_reason_t`（`...\components\esp_system\port\soc\esp32s31\reset_reason.c:19-73`）。

| 码 | 含义 | 映射到 |
|---|---|---|
| `0x1` | 上电复位 | `ESP_RST_POWERON` |
| `0x3` | 系统软件复位 | `ESP_RST_SW` |
| `0x5` / `0x6` | PMU 系统/CPU 掉电（深睡） | `ESP_RST_DEEPSLEEP` |
| `0x7` | HP WDT0（任务看门狗） | `ESP_RST_TASK_WDT` |
| `0x8` | HP WDT1（中断看门狗） | `ESP_RST_INT_WDT` |
| `0x9` | LP/RWDT | `ESP_RST_WDT` |
| `0xB` / `0xD` | HP/核心 WDT | `ESP_RST_WDT` |
| `0xC` | CPU 软件复位（`esp_restart`） | `ESP_RST_SW` |
| `0xF` | 欠压（brownout） | `ESP_RST_BROWNOUT` |
| `0x10` / `0x12` | LP WDT / 超级看门狗 | `ESP_RST_WDT` |
| `0x13` | 电源毛刺 | `ESP_RST_PWR_GLITCH` |
| `0x14` | eFuse CRC 错 | `ESP_RST_EFUSE` |
| `0x16` | **USB-JTAG** 复位 | `ESP_RST_USB` |
| **`0x17`** | **USB-UART / USB-Serial-JTAG 复位** | `ESP_RST_USB` |
| `0x18` | JTAG 复位 | `ESP_RST_JTAG` |
| `0x1A` | CPU lockup | `ESP_RST_CPU_LOCKUP` |

**实战要点**：`0x17` 不代表固件崩了 —— **打开串口这个动作本身**就会通过 USJ 复位芯片（`tools/device_test.py:4`；这也是"拔插 USB 被误判"的那次假故障，`docs/PORT_FIXES.md:24`）。想看"真实上电原因"，要么用 `esp_reset_reason()` 打印，要么抓上电瞬间的日志。

---

## 5. 调试方法

### 5.1 抓日志

| 项 | 做法 | 证据 |
|---|---|---|
| 端口 | USB-Serial-JTAG 虚拟串口（COMx），**115200** | `device_test.py:68` |
| **避免 DTR/RTS 复位** | 打开串口后**立刻**把 `dtr=False, rts=False`；否则开串口会触发一次 USB 复位，日志从 `rst:0x17` 重来 | `device_test.py:67-71`、`:4` |
| 端口会消失 | 进 U 盘模式 / 复位时串口会掉，脚本要能重开 | `device_test.py:78-85` |
| 本仓自带 | `tools/device_test.py serve`（常驻持串口，其余子命令走本地 TCP 127.0.0.1:47821）、`shot`（截屏）、`command`（注入 tap/long/swipe/key） | `device_test.py:1-25`、`:194` |
| 诊断镜像 | `idf.py -DPN_DIAG_IMAGE=ON build`（`PROJECT_VER` 带 `-diag`） | `CMakeLists.txt:26-29` |

### 5.2 日志标签速查（按"看到这行该查什么"排序）

| 标签 | 含义 | 位置 | 典型行 |
|---|---|---|---|
| `Present mode=` | 每次推屏的最终模式/原因/耗时 | `app_main.c:1110` | `Present mode=2 reason=menu-gc16 body=0 prepare=140 ms panel=500 ms` |
| `Display stages` | 推屏分段：dirty/convert/maintenance/power/scan/remember | `app_main.c:1111` | `... power=113 ms scan=500 ms` |
| `MENUDBG` | 菜单第几次呼出、模式、驱动区域 | `app_main.c:1119` | `MENUDBG: count=4 mode=GC16 area=684x1216@0,0 gc16=1` |
| `SETUIDBG` | 设置项切换前后的档位、是否真重绘、最近推屏区域/模式 | `app_main.c:5051` | `SETUIDBG: option=… old=… new=… redraw=… area=… drv=… mode=…` |
| `CLEAN:` | 擦白预扫耗时 | `app_main.c:1021` | `CLEAN: white pass cycles=1 area=684x1216 elapsed=270 ms` |
| `RIPDBG` | 水波纹每条带的源相窗口与像素数（诊断用，默认开） | `device_ripple.c:139` | `RIPDBG band=0 from=7 to=36 pixels=…` |
| `RTIME` | 翻页分段计时（只记录不改路径） | `app_main.c:498` | 一组 `NEXT` 各阶段耗时 |
| `KEYMAP` | 物理键位 ↔ 角色映射（每键 500 ms 限频） | `app_main.c:4639`（角色名 `:4606-4612`、限频 `:4637`） | `KEYMAP key=0 role=menu-confirm reading=1` |
| `COVERKEY` | 盖板三键 raw 命中（含抑制屏内触点） | `pn_board_init.c:190`、`:232` | `COVERKEY: raw=(100,1600) key=0 suppress=1` |
| `VOLKEY` | 音量键短按/长按重复 | `pn_volkey.c:99` | `key=up event=long-repeat` |
| `FLDBG` | 前光实际输出变化 | `pn_frontlight.c:64` | `FLDBG: cool=20 warm=0` |
| `VCOMD` | VCOM 来源/写入/回读校验 | `epd_board_adapter.c:32`、`app_main.c:5368` | `VCOMD set mv=1200 reg3=0x78 reg4=0x00 ok=1` |
| `LOCKDBG` | 锁屏绘制时的电量/时钟/模式 | `app_main.c:1664-1665` | `LOCKDBG: battery=… clock_known=1` |
| `KEYDBG` | 电源键强制关机事件 | `app_main.c:5322` | `KEYDBG force_off duration_ms=8000 action=flash+pulse` |
| `SHUTDOWN` | 关机闪屏与脉冲结果 | `app_main.c:5314-5334` | `SHUTDOWN flash timing total_ms=…`、`pulse attempt=1` |
| `TOUCHDBG` | 触摸低功耗请求（空实现，仅记录） | `pn_board_init.c:326`、`:332` | `TOUCHDBG: lowpower enter request mode=…` |
| `WAKEKEY` | 共享 INT 的锁存清除/唤醒源 | `pn_wakekey.c`（标签见 `pn_wakekey.h:4`） | 唤醒链路追踪 |
| `PMUDBG` | PMU 后端探测与状态 | `pn_pmu_native.c:46`、`read_pico_pmu.c:898` | `PMUDBG backend=… identity=… pwr=…` |
| `PN_SCAN` | 开机扫描档位与 prefill | `pn_board_init.c:164` | `PN_SCAN boot scan FULL @20MHz prefill=192` |
| `PN_WAVE_INIT_OK` | 波形表构建完成 | `pn_board_init.c:134` | `e0470 tables built` |
| `ELECCHK` | 电气层自检（引脚电平 + TPS 寄存器 + TCA 端口） | `pn_board_init.c:66` | `ELECCHK TPS reg3=… reg4=… TCA P0=…` |
| `OFFLINE_ORDER` | 开机只释放 GPIO hold（与官方一致） | `pn_board_init.c:58` | `gpio holds released only` |
| `PWRHOLD` | 电源保持断言/复检 | `pn_power_hold.c`（标签 `:39`） | `PWRHOLD …` |
| `USBDBG` | USB 复用器/PY 交接 | `device_usb_board.c:96`、`:102` | `USBDBG: usb mux=OTG (GPIO36=0)` |
| `LCDENTER` | 进入一次相扫描（lines/cyc/base） | `render_lcd.c:194` | `LCDENTER enter lines_total=… cyc=… base=…` |
| `epd_path` / `epdiy` | 驱动层差分/扫描耗时 | `highlevel.c:116`、`:290` | `[upd] full draw_base …`、`diff: … draw: …` |
| `profile phase=` | 阶段耗时/池峰值（`CONFIG_PN_PROFILE` 更详细） | `app_main.c:654` | `profile phase=epub.open elapsed_us=…` |
| `EPUBDBG` / `EPUBW` | EPUB 打开链路分段 / 可容错资源缺失告警 | `pn_epub_diag.h:12-13` | `EPUBDBG step=resolve result=10 …` |
| `GLYPHDBG` | 字形缓存/光栅/IO 统计 | `pn_reader_app.c:65`、`pn_font.c:111-113` | 每页统计 |

### 5.3 编译期开关（改行为前先确认它们是几）

| 开关 | 默认 | 作用 | 证据 |
|---|---|---|---|
| `PN_CLEAN_WHITE_PASS` | **1** | 定期 GC16 前加擦白 | `app_main.c:141-142` |
| `PN_HBAND_ENABLE` | **0**（冻结） | 横条逐带刷新 | `device_hband.h:14-17` |
| `PN_HBAND_COUNT` | 12 | 横条条数 | `device_hband.h:21-24` |
| `PN_RIPPLE_DIAG` | **1** | 水波纹 RIPDBG 日志 | `device_ripple.c:4-8` |
| `PN_DIAG_IMAGE` | OFF | 诊断镜像 | `CMakeLists.txt:26-29` |
| `PN_BLE_TURNER_BUILD` | OFF | BLE 构建 | `CMakeLists.txt:31` |
| `CONFIG_PN_PROFILE` | 未开 | 详细 profile/堆栈日志 | `app_main.c:651-688` |
| `PN_DEVICE_TEST_CONSOLE` | 由测试台决定 | 界面分段日志/测试控制台 | `app_main.c:645-650` |

### 5.4 加日志的纪律（踩过的坑）

| 坑 | 结论 | 证据 |
|---|---|---|
| 在扫描/供数热路径加 `ESP_LOGW` | 会撑爆 4 KB 预处理线程栈 → 硬崩 | `docs/WHITE_PUSH_PROGRESS.md:63` |
| 一次性日志 | 开机瞬间打完，抓不到 → 用全局变量 + 周期日志 | 同上 `:64` |
| 日志放事件分支/主循环 | 空闲不执行/被长任务占住 → 用独立任务 | 同上 `:65` |
| 产品镜像的堆统计 | 只读 O(1) 计数，不遍历最大块（PSRAM 最大块遍历会落在扫描里触发欠载） | `app_main.c:676-680` |

---

# 二、差异详解

## 6. 口径与约定

### 6.1 三类"上游"

| 简称 | 实体 | 用途 |
|---|---|---|
| **上游 v1.2.7** | `D:\deepseek\pn127`（完整克隆） | 移植起点；本机绝大多数补丁相对它生成 |
| **上游 v1.3.6** | `D:\deepseek\pn136` + `D:\deepseek\UPSTREAM_136_DIFF.md` | 本次同步目标；只对 10 个文件产生真冲突 |
| **上游驱动** | `pn_epd_cloudzao`（CloudZao v2.0.86 谱系） | 替换了上游的 `epdiy`（Xtensa 汇编，S31 不可用） |

### 6.2 差异总量（可复核）

| 口径 | 数值 | 证据 |
|---|---|---|
| 我们改了 **且** 上游 v1.3.6 也改 = 必须三方合并的文件 | **10 个** | `D:\deepseek\UPSTREAM_136_DIFF.md:420-433` |
| `app_main.c` 相对上游 v1.3.6 的净差异 | **+534 / −45（56 hunk）** | `our_patches/phase6_backup/phase6_report.md:76` |
| `app_main.c` 合并前的我方补丁 | +536 / −47（57 hunk） | 同上 `:75`、`hunk_table.md:61` |
| 我方补丁行在合并结果中的存活率 | 536 行里 534 行原样命中，2 行按裁决改写 | `phase6_report.md:25-26` |
| 上游 v1.2.7→v1.3.6 自身 | 397 文件（+234/−0/改 163），固件源码 +10,212/−1,416 | `UPSTREAM_136_DIFF.md:133-135`、`:144` |

### 6.3 路径缩写约定

| 写法 | 实际路径 |
|---|---|
| `.../epdiy/xxx` | `components/pn_epd_cloudzao/cloudzao/boards/common/display/epdiy/xxx` |
| `.../panel/xxx`、`.../output_lcd/xxx`、`.../output_common/xxx`、`.../waveforms/xxx` | 上述目录的子目录 |
| `pn127/.../xxx` | `D:\deepseek\pn127\components\<对应组件>\xxx` |
| 裸文件名（如 `highlevel.c:350`） | 指上一行已给出的完整路径 |
| `epdiy.h` | **两份同名文件**：本仓 `components/epdiy/include/epdiy.h` 只是 3 行转发壳，真值在 CloudZao 那份；引用时已写全路径 |

### 6.4 本质差异（一句话）

上游是 **Xtensa ESP32-S3 + 16 bit 并口 + CW32 PMU + epdiy 原生波形引擎**；
本机是 **RISC-V ESP32-S31 + 8 bit 并口 + 无 PMU（PCF8563/BQ27220/CX25601N 直连）+ CloudZao 驱动**。
面板同为 1216×684，但**逻辑方向**（竖屏 684×1216）、**帧布局**（板行 683−x、半字节列 y）、**波形表来源**、**LUT 布局**全部不同 —— 这是后面所有差异的根。

---

## 7. 仓库拓扑：组件级差异

| 类别 | 上游 | 本机 | 证据 |
|---|---|---|---|
| 显示驱动 | `components/epdiy`（35 文件，含 `diff.S` 向量汇编） | `components/epdiy` 仅 8 个**转发壳**，真身在 `components/pn_epd_cloudzao`（150+ 文件，RISC-V） | `components/epdiy/CMakeLists.txt:5`（`REQUIRES pn_epd_cloudzao`）、`docs/CHECKLIST_127.md:12` |
| 板级抽象 | `components/read_pico`、`read_pico_pmu`、`cst836u`、`fca9555`、`sy7636a`、`sc7a20h`、`pwm_audio` | **全部由 `components/pn_board_shim` 一个组件承接** | `pn_board_shim/CMakeLists.txt:3-5` |
| 产品层 | `main/app_main.c` 等 11 文件 | `components/pn_main/*` | `pn_main/CMakeLists.txt:2` |
| 波形表 | `e0470_epaper_waveform`（mindreset） | 同名组件**逐字节保留**，另加 CloudZao 的 `MY_WAVEFORM` 一族 | `UPSTREAM_136_DIFF.md:175-178`、`.../waveforms/my_waveform.c:22-30` |
| 移植期遗留组件 | — | `pn_edc`、`pn_scan`（`MINIMAL_BUILD`，不进固件） | `CMakeLists.txt:36`、`pn_scan/CMakeLists.txt:4` |
| BLE | v1.3.6 新增 `pn_ble_turner`（完整 NimBLE 实现） | 组件在，但**只编桥接** | `pn_ble_turner/CMakeLists.txt:15` |
| 构建默认值 | v1.3.6 根 CMake 缺省**自动叠加** `sdkconfig.ble-turner` | **故意不叠加** | `CMakeLists.txt:3-9`、`:31` |

> `pn_frontlight` / `pn_volkey` / `pn_light_prefs` **不是独立组件**：前两个在 `components/pn_board_shim/`（`pn_board_shim/CMakeLists.txt:3` 的 SRCS），`pn_light_prefs.c/.h` 在 `components/pn_storage/`（`pn_storage/CMakeLists.txt:1`）。同步时按"文件"保护。

---

## 8. 显示驱动（epdiy → CloudZao）

### 8.1 旋转常量 `EPD_ROT_INVERTED_PORTRAIT`

| 项 | 内容 |
|---|---|
| **上游用什么** | 同样是 `EPD_ROT_INVERTED_PORTRAIT`：`pn127/components/read_pico/read_pico_init.c:38` |
| **本机位置** | `components/pn_epd_cloudzao/cloudzao/boards/common/display/epdiy/epd_panel.c:46` |
| **改了什么** | 移植早期曾用 `EPD_ROT_PORTRAIT`，后**改回与上游一致**的 `INVERTED_PORTRAIT`（是"归位"，不是独创） |
| **为什么** | 板级帧由 `pn_device_frame_copy()` 写成"逻辑 (x,y) → 板行 683−x、半字节列 y"（`components/pn_main/device_frame.h:7-9`）。`INVERTED_PORTRAIT` 的 `_inverse_rotated_area()` 正是这个映射的逆（`highlevel.c:192-197`）；`PORTRAIT` 与之差 180°，局部刷新区域落到镜像位置 |
| **原理** | 旋转只影响两件事：①局部区域反演 `_inverse_rotated_area()`（`highlevel.c:171-203`）；②`epd_draw_pixel()` 等图元；**不改变 LCD 逐行扫描方向**（`epd_panel.c:36-45` 注释）。本应用不用图元接口，所以旋转唯一可见效果就是"局部框落在哪" |
| **影响** | 用 `PORTRAIT` 时：设置页选中态不刷新（框镜像到背面）、水波纹翻页留矩形残影（`docs/PORT_FIXES.md:10`）。归位后 `app_main` 里原先的 180° "预翻转补丁"整段删除（`app_main.c:779-784`） |

```c
/* epd_panel.c:36-46 —— 旋转与帧布局必须成对成立 */
epd_init(&epd_board_adapter, &E0470A14_AF, EPD_LUT_1K);   // 1 KiB LUT，见 §8.4
epd_set_vcom(EPD_VCOM_MV);
epd_set_rotation(EPD_ROT_INVERTED_PORTRAIT);
my_waveform_init();
s_hl = epd_hl_init(&MY_WAVEFORM);
```

`EPD_ROT_*` 枚举：`components/pn_epd_cloudzao/cloudzao/boards/common/display/epdiy/epdiy.h:128-132`（LANDSCAPE=0 / PORTRAIT=1 / INVERTED_LANDSCAPE=2 / INVERTED_PORTRAIT=3）。

### 8.2 区域刷新：S4 传脏行/脏列、S5 只回写脏行

| 项 | 上游 v1.2.7 | 本机 |
|---|---|---|
| 入口 | `hl_update_area(...,force_full)` 静态函数 + `epd_hl_update_area_full()` 包一层（`pn127/components/epdiy/src/highlevel.c:184-186`、`:301-305`） | 同名 API 拆成两个实现：`epd_hl_update_area()`（`highlevel.c:205`）、`epd_hl_update_area_full()`（`highlevel.c:325`） |
| 标脏范围 | `force_full` 时按 `area` 标脏行 + `epd_difference_column_range()` 的列段（`pn127:209-221`） | **S4**：`area` 内行全标脏、`[area.x/2, (area.x+area.width+1)/2)` 字节列全标 0xFF，再交给 `epd_draw_base()` → **区域外不驱动**（`highlevel.c:338-350`，注释 `/* S4: 区域外不驱动 */`） |
| 回写 back_fb | 只回写 `dirty_lines[l]` 为真的行，列段受 `epd_difference_column_range` 限制（`pn127:249-279`） | **S5**：只回写 `dirty_lines[y]` 为真的行，整行 `memcpy`（`highlevel.c:352-359`，注释 `/* S5: 只回写被驱动的脏行 */`） |
| 为什么这么改 | CloudZao 驱动把"差分计算"与"扫描"分离在 `render_lcd.c`；`epd_draw_base()` 只按 `dirty_lines/dirty_columns` 出数 → **脏位图是唯一能表达"区域外不驱动"的通道** | 同左 |
| 原理 | `dirty_columns` 一字节覆盖 8 个像素（4bpp 半字节；`render_context.c:100-117` 的 `epd_populate_line_mask()` 把列脏位扩成行掩码） | — |
| 参数 | 行脏位图 `bool[684]`；列脏位图 `epd_width()/2 = 608 B`（片内） | `highlevel.c:53-57` |
| 影响 | 局部刷新只扫变化像素；S5 保证**没被驱动的行不会污染 back_fb 参考**，否则下一次差分会拿"假参考"算出漏刷 | 残影不外溢 |

```c
/* highlevel.c:325-361（节选）—— S4 标脏 + 扫描，S5 回写 */
for (int y = y0; y < y1 && y < epd_height(); y++) state->dirty_lines[y] = true;   // S4
for (int b = bx0; b < bx1 && b < epd_width() / 2; b++) state->dirty_columns[b] = 0xFF;
err = epd_draw_base(epd_full_screen(), state->difference_fb, diff_area,
                    MODE_PACKING_1PPB_DIFFERENCE | mode, temperature,
                    state->dirty_lines, state->dirty_columns, state->waveform);
if (err == EPD_DRAW_SUCCESS)
    for (int y = y0; y < y1 && y < epd_height(); y++) {
        if (!state->dirty_lines[y]) continue;   // S5
        memcpy(state->back_fb + buf_width / 2 * y, state->front_fb + buf_width / 2 * y, buf_width / 2);
    }
```

补充：`epd_hl_update_area()` 里把 `diff_area` 设成全屏（`highlevel.c:239-242`）是为了让扫描覆盖整帧（LCD 必须逐行出数），真正限制驱动范围的是脏位图 —— 与上游"靠 `diff_area` 限定"是结构性差异，勿误判为"退化成全屏"。

### 8.3 前导相跳过（leading skip）：移植 + 分带扫描时必须关闭

| 项 | 内容 |
|---|---|
| **上游行为** | epdiy 原生：`epd_set_leading_skip()` / `epd_last_leading_skip()` / `epd_leading_skip_discard()`（`pn127/components/epdiy/src/render.c:93-102`、`pn127/components/epdiy/src/epdiy.h:543-557`） |
| **本机位置** | 实现在 CloudZao 渲染器：`render.c:134-163`（开关与状态）、`render.c:219-250`（`leading_skip_frames()`）、`render.c:354-373`（在 `epd_draw_base()` 里按 `skip` 前移起始相）；兼容壳 `components/epdiy/pn_epd_compat.c:19-21` |
| **开启点** | `pn_board_init.c:137` `epd_set_leading_skip(true)`，位置在 `e0470_waveform_init()` 之后、`EpdPanel_Init()` 之前 —— 与上游 `read_pico_init()` 顺序一致（`pn_board_init.c:133-139`） |
| **为什么默认开** | 37 相 GL16 表里前几相常常"无事可做"，跳过省时间（`skipped` 会出现在 `device_hband` 摘要里，`device_hband.c:136`） |
| **为什么分带扫描要关** | 分带载体让第 b 条带从源相 `f-b` 起步（`device_ripple.c:119-127`）。若整帧只做一次前导跳过，晚起步的带会**从源相中段开始**，起相里的擦白/压黑被截掉 → 上一页文字残留在该带 |
| **代码位置** | `app_main.c:986` `if(!flat_engine)epd_set_leading_skip(false);` → 扫描 → `app_main.c:988` 恢复。平铺（单表）路径保持跳过，避免"直接"档变慢（注释 `app_main.c:979-985`） |
| **另一个必须丢弃缓存的地方** | 载体是**复用静态对象**，驱动按指针缓存"最早动作相"，换表后必须 `epd_leading_skip_discard()`（`device_ripple.c:217-224`）；差分算完但没扫描时也要丢弃（`highlevel.c:230-235`） |
| **影响** | 不关：水波纹/分带翻页出现"矩形残影或细纹"（`docs/PORT_FIXES.md:11`）；不 discard：上一张 48 相表的首相让下一轮跳过过多，每条带少跑起相 |

### 8.4 水波纹残影根因：S31 的 1 KiB LUT 布局 ≠ S3 的 uint32 布局

这是本次移植**最隐蔽**的坑，代码里已有完整注释：`components/pn_main/device_ripple.c:53-77`。

| 维度 | S3 / Xtensa（上游 epdiy） | S31 / RISC-V（本机） |
|---|---|---|
| 1 KiB 表语义 | `uint32_t lut[256]`：**每项一个 32 位字**（`lut.c:363-374` 的 `lut32[index]`） | **每项 1 字节**，另有 **3 份预移位副本**：p0 在 `0x300`、p1 在 `0x200`、p2 在 `0x100`、p3 在 `0x000`（`lut.c:313-319` 逐个 `<<2/4/6` 生成；`device_ripple.c:53-59` 注释） |
| 取 1 个像素动作 | `(uint8_t)(table[diff] << (2*lane))` | `((const uint8_t*)table)[(3-lane)*256 + diff]`（`device_ripple.c:69-71`） |
| 清零同色项 | `table[(v<<4)|v] = 0`（`device_ripple.c:73`） | 必须**四份副本都清**（`device_ripple.c:63-66`） |
| 跨段拼包（4 像素组横跨两条带） | 逐像素查同一张表再移位拼字节 | 逐像素按各自带的表查 `(3-lane)*256+diff`，天然落在正确位段（`device_ripple.c:146-150`、`:158-171`） |

**根因链条**：早期代码按 S3 的 `uint32` 下标去"清零同色项/拼包"，在 S31 上等价于**清错 4 字节组、并删掉真实迁移**（`device_ripple.c:55-59`）→ "水波纹矩形残影/细纹"（`docs/PORT_FIXES.md:11`）。
**修复**：清零走 `ripple_zero_same()`（四副本），取动作走 `ripple_table_action()`（按 lane 选副本），跨段走 `mixed_group()`。
**连带约束**：1 KiB 表必须**片内**分配（`app_main.c:907` `MALLOC_CAP_INTERNAL`），8 带 × 1 KiB = 8 KiB（`PN_RIPPLE_BANDS 8`，`components/pn_display/include/pn_ripple.h:15`）。

### 8.5 波形表：相数、来源与使用场景

| 表 | 相数（GC16/GL16/DU） | 用途 | 证据 |
|---|---|---|---|
| `E0470_WAVEFORM` | **36 / 37 / 20** | 阅读退出整屏 GC16、供数欠载恢复、GL16 正文对齐表的源表 | `e0470_epaper_waveform.h:42-44`、`:66-67`；使用点 `app_main.c:927`、`:1084` |
| `E0470_FULL_WAVEFORM` | **48 / 48 / 20** | 所有"要清残影"的整屏 GC16（`full_gc16` 临时挂上）、高清档 48 相（`crisp_wave`） | `e0470_epaper_waveform.h:42-45`；`app_main.c:878`、`:897` |
| `MY_WAVEFORM`（CloudZao 厂商表） | **48 / 48 / 20** + 白底 `15→15` 补推 | 开机默认 `hl.waveform`；管理页/菜单等非引擎路径的底表 | `waveforms/my_waveform.c:22-30`、`:128-133`；`app_main.c:5359` |
| `my_waveform_fast()` | 36 / 37（裁剪） | 设置里"均衡/快速"档 | `my_waveform.c:135-136`、`:178-189` |
| `E0470_FOLLOW_WAVEFORM` | DU **8** 相 | 极速翻页（`MODE_DU` + FAST 扫描）、关机反色闪存 | `e0470_epaper_waveform.h:78-81`；`app_main.c:1001`、`:5292` |
| `my_waveform_gray8()` | 30 / 30 | 抗锯齿 8 灰档（备选，非默认） | `e0470_epaper_waveform.h:47-54`、`my_waveform.c:191-201` |

- **相数从哪来**：`E0470_WAVEFORM` 是"48 相全表按主动段裁剪"：`E0470_TRIM_ERASE_MAX 11 / SAT_CUT 5 / WHITE_SAT_CUT 0 / HOLD 3`（`e0470_epaper_waveform.h:62-67`），启动时 `e0470_waveform_init()` 裁剪 + 给 GL16 白底补 2 次白推（`e0470_epaper_waveform.c:242-259`、`:126-143`）。
- **为什么默认不用 48 相**：注释给了实测结论——"完整 48 相实测未明显改善边缘残影，恢复已验证的裁剪，避免无收益地增加约 150 ms"（`e0470_epaper_waveform.h:56-61`）。
- **为什么清残影必须 48 相全表**：裁剪版清不掉整屏同色项；`full_gc16` 分支显式换表（`app_main.c:876-878`），日志 `clean waveform=full-gc16 phases=48`（`app_main.c:1109`）。
- **选择规则一句话**：**局部/常规用裁剪表，整屏清残影用 48 相全表，退出阅读用原表（36 相）** —— 分别对应 `app_main.c:898`（GL16 引擎源）、`:878`（full_gc16）、`:927`（reading_exit）。

### 8.6 时序参数（pclk / 行 / prefill）

| 参数 | 上游 v1.2.7 | 本机 | 证据 |
|---|---|---|---|
| 面板总线 | 16 bit，`bus_speed 24` | **8 bit，`bus_speed 20`** | 上游 `E0470_DISPLAY`；本机 `displays.c:78-85` |
| pclk | **18 MHz** | **20 MHz**（开机用 `bus_speed*8/bus_width`） | `pn127/components/read_pico/read_pico_init.c:22`；`pn_board_init.c:46`、`:158-171` |
| 每时钟像素数 | `bus_width/2 = 8` | `bus_width/2 = 4` | `pn_epd_timing.c:98` |
| 行数据时钟 `L_DL` | 152 | **304** | 同上 |
| 行消隐下界 | `L_SL ≥ 0.3 µs`、`L_BL ≥ 0.8 µs`、`L_EL ≥ 4 clk` | 同 | `pn_epd_timing.c:33-35` |
| 行长 | 由帧目标反推 ≈ **16 µs** | **17 µs**（304+6+16+4=330 clk / 20 MHz） | `pn_epd_timing.c:106-118`；上游 `read_pico_epd_timing.c:92-95` |
| 帧行数 | 1+4+684+12 = **701** | 同 | `pn_epd_timing.c:39-41`、`:100` |
| 帧周期 | 11090 µs 目标 → 16 µs×701 ≈ 89 Hz | 17 µs×701 = **11917 µs → 83.9 Hz** | `e0470_epaper_waveform.h:71`、`pn_epd_timing.c:128-130` |
| 每相扫描 | 684×16 µs = **10.9 ms** | 684×17 µs = **11.6 ms** | `docs/TODO_PERF.md:11` |
| 相节拍（软件限速） | — | `EPD_PHASE_HZ 85`（11.76 ms/相） | `render_lcd.c:98-100`、`:237-239` |
| CKV 高电平 | 盖住有效数据，上限厂家 LGONL | `max(数据末,134)` 且 `≤ 行长−1.2 µs` → **15.8 µs 高 / 1.2 µs 低** | `pn_epd_timing.c:132-138` |
| prefill | **32（FULL）/ 64（FAST）** | **192 / 192** | `pn127/.../read_pico_epd_timing.c:144`；`pn_epd_timing.c:158`；默认值 `render_lcd.c:101` |
| pclk 安全档 | — | 12 MHz（欠载后退回） | `app_main.c:691-692`、`:1080-1084` |

**prefill 192 的真相**：实测**没有**性能收益（`docs/TODO_PERF.md:13`），它只加大"每相开扫前的预填行"以避免供数等待；瓶颈是相节拍（§15.1）。

---

## 9. 硬件与板级参数

常量集中在 `components/pn_epd_cloudzao/config.h` 与 `components/pn_board_shim/`。

### 9.1 面板与帧布局

| 项 | 值 | 证据 |
|---|---|---|
| 物理面板 | 1216×684（E0470A14-AF，34 pin） | `config.h:8-9`、`epd_panel.c:29` |
| 逻辑 UI | **684×1216（竖屏）** | `config.h:8-11` |
| 内容内缩 | 四边各 2 px（壁纸/关机画面用全幅） | `config.h:10-16` |
| 灰阶 | 16 级（4bpp 帧缓冲，stride 608 B，415,872 B） | `config.h:128`、`highlevel.c:32`、`docs/STATUS.md:43` |
| 并行口 | 8 bit（D0..D7 = GPIO8..15） | `config.h:23-30` |
| 控制脚 | XCL 16 / XLE 17 / XOE 18 / XSTL 4 / MODE 19 / CKV 40 / SPV 35 / BORDER 37 | `config.h:31-38` |
| 板级帧↔逻辑帧 | 逻辑 (x,y) → 板行 683−x、半字节列 y | `device_frame.h:7-9` |

### 9.2 VCOM：1200 mV、0x03/0x04、回读校验

| 项 | 内容 |
|---|---|
| **默认值** | `EPD_VCOM_MV 1200`（`config.h:20`）；合法校准范围 `1000..3000 mV`（`config.h:21-22`） |
| **上游值** | 1290 mV（`pn127/components/read_pico/read_pico_init.c:23`） |
| **为什么 1200** | 本机面板批次不同，1200 mV 由实机对比选定；面板极性由硬件决定，写寄存器时取绝对值 |
| **写哪个寄存器** | TPS65185@`0x68`（`tps65185.c:14`），9 位 DAC：`VCOM = code × −10 mV`（0…−5.11 V）。**先写 `0x04`（VCOM2 bit0 = code[8]）再写 `0x03`（VCOM1 = code[7:0]）**，让 9 位值随低字节写一次性生效（`tps65185.c:67-78`、`epd_board_adapter.c:940-946`） |
| **回读校验** | 写后读回 `0x03/0x04` 逐字节比对，失败重试 **3 次**（间隔 2 ms），打印 `VCOMD set mv=… reg3=… reg4=… ok=0/1`，**绝不静默通过**（`epd_board_adapter.c:946-981`） |
| **每次上电都重写** | `epd_board_poweron_once()` 末段再次 `tps_vcom_apply(vcom)`，失败则走完整上电重试（`epd_board_adapter.c:1081-1087`） |
| **应用层覆盖** | 只有 PMU 给出真实标定值（1000..3000 mV）才覆盖；native getter 未标定返回 0=未知 → 保持 config（`app_main.c:5361-5371`） |
| **历史坑** | 早期 `set_vcom()` 只存变量不写 TPS，且被两处 1500 mV 覆盖；已移除（`docs/PORT_FIXES.md:21`、`pn_board_init.c:148-151`）。`pn_board_init.c:148` 注释仍写"当前 2000 mV"，**是过时注释**，事实以 `config.h:20` 的 **1200** 为准 |

### 9.3 TPS65185 上电时序（power 阶段 ≈113 ms）

| 步骤 | 动作 | 参数/证据 |
|---|---|---|
| 1 | `PWRUP=0 + WAKEUP=1` → STANDBY，I2C 可用 | `epd_board_adapter.c:1007-1012` |
| 2 | 等 WAKEUP→I2C | `EPD_TPS_WAKEUP_DELAY_US 4000`（4 ms，手册 ≥1.8 ms）`config.h:19` |
| 3 | probe + 读 REVID | `epd_board_adapter.c:1014-1024` |
| 4 | 写 `UPSEQ0=0xE4`、`UPSEQ1=0x55` | `epd_board_adapter.c:1027-1028` |
| 5 | 拉高 `PWRUP + VCOM_CTRL`（上升沿启动升压） | `epd_board_adapter.c:1038-1040` |
| 6 | 轮询 `PWR_GOOD`（TCA P0.7） | 上限 **200 ms**，1 ms/轮 `:1042-1056` |
| 7 | 写 `ENABLE=0x3F` | `:1073-1079` |
| 8 | 下发并校验 VCOM（≤3 轮） | §9.2 |
| 9 | 轮询 PG 寄存器 `0xFA` | ≤200 次 × 1 ms `:1093-1102` |
| 10 | 打开输出使能 | `:1104-1108` |

**113 ms 的口径**：实机日志 `Display stages … power=… ms` 的实测值（字段定义 `app_main.c:1111`），即"从 `epd_poweron()` 到开始扫描"；**代码中没有 113 这个常量**，它由上面 10 步累加，随重试次数/温度/PG 建立时间浮动（典型 100~130 ms）。主要成本在第 6 步 PG 轮询与第 8 步 VCOM 校验。
**影响**：`present_panel()` 为此做"高压轨空闲保活 **8 s**"（`RAILS_IDLE_MS`，`app_main.c:690`、`:1107`），连续翻页不断电；空闲 8 s 才 `epd_poweroff()`。

### 9.4 TCA9555 引脚分配

| 引脚 | 宏（config.h 行） | 用途 | 备注 |
|---|---|---|---|
| P0.0 | `EPD_TPS_IO_VCOM_CTRL 0`（`:39`） | TPS VCOM 使能 | 与 P0.1/P0.2 构成 TPS 控制 |
| P0.1 | `EPD_TPS_IO_PWRUP 1`（`:40`） | TPS PWRUP | 上升沿启动升压 |
| P0.2 | `EPD_TPS_IO_WAKEUP 2`（`:41`） | TPS WAKEUP | 进 STANDBY |
| P0.3 | `EPD_IO_MOTOR 3`（`:76`） | 震动马达（高有效） | 短震 50 ms（`:77`） |
| P0.4 | `EPD_IO_PA_EN 4`（`:46`） | 功放使能（NS4150） | 高有效 |
| **P0.5** | `EPD_IO_CAM_SCR_EN 5`（`:47`） | **摄像头/屏幕电源** | 曾被误当 SY_PGOOD（`docs/PORT_FIXES.md:22`） |
| **P0.7** | `EPD_TPS_IO_PWR_GOOD 7`（`:42`） | **TPS 电源良好输入** | 上电第 6 步轮询 |
| P1.0 | `EPD_IO_VOL_UP 8`（`:89`） | **音量+** | 低有效，§11.2 |
| P1.1 | `EPD_IO_VOL_DOWN 9`（`:90`） | **音量−** | 低有效 |
| P1.2 | `EPD_IO_TP_RST 10`（`:54`） | 触摸/4G 共享复位（**运行期保持高**） | 与 GC2145 共用，禁止运行期拉低（`:55`） |
| **P1.3** | `EPD_IO_PWR_PULSE 11`（`:91`） | **关机脉冲**（默认低） | 100 ms×15 次（`:92-93`） |
| P1.4 | `EPD_IO_BT_PA_PWR 12`（`:56`） | 4G/蓝牙/功放共享电源（**保持高**） | 高有效 |
| P1.5 | `EPD_TPS_IO_INT 15`（`:43`） | 中断（仅取 Port1 编号） | 与 P1.7 共用 Port1 |
| **P1.7** | `EPD_IO_POWER 15`（`:88`） | **电源键** | 短按锁屏、长按 8 s 强关（§11.6） |
| INT | `IO_EXPANDER_INT_GPIO 2`（`:53`） | TCA INT#（开漏，与加速度计 INT1 线与） | 浅睡唤醒源（`device_sleep.c:136-140`） |

**电源保持**：`pn_power_hold_assert()` 把 Port1 输出锁存钉在运行态（P1.3=0、P1.2/P1.4=1），**200 ms×10 次**重试、**5 s** 周期复检（`pn_power_hold.c:7`、`:21-22`、`:49-50`、`:68`）。官方固件由 `boards/common/power/` 负责，本移植缺该子树故自建（`pn_board_init.c:140-147`）。

### 9.5 触摸 FT6336U 与盖板三键

| 项 | 值 | 证据 |
|---|---|---|
| 触摸 IC | FT6336U @ `0x38`（与 TPS/TCA 共用 I2C） | `config.h:80` |
| INT | GPIO5 | `config.h:81` |
| 盖板键 Y | **1600**（屏外） | `config.h:82` |
| 命中容差 | **±30** | `config.h:83` |
| 三键 raw X | **100 / 200 / 300** | `config.h:84-86` |
| 命中判定 | 在 `touch_input_set_sample_cb()` 的 **raw 值**上做（驱动会把屏外 y 夹回显示区，raw 仍完整） | `pn_board_init.c:186-223`、`:257-278` |
| 命中后 | ①抑制屏内触点 ②raw 点作为**合成触点**交回触摸流，由 `pn_key_feed()` 产生短按/长按 | `pn_board_init.c:235-255`、`:280-282` |
| 长按阈值 | 600 ms | `pn_key.h:29` |
| 抬键判定 | 连续 **2** 次空采样 | `pn_key.c:35-42` |
| 触摸低功耗 | **no-op**（寄存器未暴露），只打日志 | `pn_board_init.c:320-334`、`docs/PORT_FIXES.md:51` |

> 三键是**三个独立感应点**，不是屏宽三等分。上游按 160 px 三等分（中心 80/240/400，`pn127/components/pn_ui/include/pn_key.h:13`），在本机 200 与 300 都会落进中键 → 两个键失效（`pn_key.h:16-20`）。

### 9.6 前光 YX6016N

| 项 | 值 | 证据 |
|---|---|---|
| 冷光 | **GPIO6**（EN/PWM） | `config.h:98` |
| 暖光 | **GPIO7**（EN/PWM） | `config.h:99` |
| 硬件能力位 | `BOARD_HAS_FRONTLIGHT 1` | `config.h:100` |
| 输出上限 | **10%** 占空比 | `config.h:101` |
| LEDC | 低速、`TIMER_0`、通道 0/1、**10 bit**、**20 kHz** | `pn_frontlight.c:21-27` |
| 逻辑→占空比 | `duty = 1023 × percent × 10 / 10000` | `pn_frontlight.c:40-47` |
| 步进 | 5%/档（20 格） | `PN_LIGHT_STEP_PERCENT 5`、`pn_settings_ui.c:406-409` |
| 挂起 | 锁屏/待机物理输出置 0，恢复还原 | `pn_frontlight.c:148-162` |
| 上电即接管 | bring-up 后立刻把 GPIO6/7 配成 LEDC 输出并保持 0（防悬空） | `app_main.c:5347-5351` |

### 9.7 USB：USB-Serial-JTAG 与 OTG 二选一

| 项 | 内容 | 证据 |
|---|---|---|
| 板级开关 | **ANA_SW = GPIO36**：高 = USJ，低 = OTG | `config.h:57`、`device_usb_board.c:47-49`、`:100-116` |
| 为什么需要 | S31 的 OTG 只有 **UTMI PHY**，USJ 是独立 FSLS PHY，两者共享板级 USB-C | `device_usb_board.c:80-84` |
| 进入 U 盘 | 释放 USJ → `ana_sw_set(false)` → `usb_new_phy(OTG, DEVICE, HIGH)` | `device_usb_board.c:86-105` |
| 退出 | 断开 USJ pad → `ana_sw_set(true)` → 等主机卸掉 MSC 再重新枚举 | `device_usb_board.c:108-119` |
| SD 引脚（MSC） | CLK 24 / CMD 25 / D0 20 / D1 21 / D2 22 / D3 23（4-bit） | `config.h:104-109` |
| 卸载 | MSC 交接前必须真正 `esp_vfs_fat_sdcard_unmount`（早期空桩→进入即失败） | `docs/PORT_FIXES.md:30`、`pn_board_sd.c:94` |
| 互斥 | USB 独占 SDMMC；退出先封回调再排空 | `device_usb_board.c:2-6` |

---

## 10. 应用层差异（相对上游 v1.3.6 的 10 个冲突文件）

### 10.0 冲突文件清单（同步时必查）

| # | 文件 | 我方补丁（vs v1.2.7） | 上游 v1.2.7→v1.3.6 | 现状 |
|---|---|---|---|---|
| 1 | `components/pn_main/app_main.c` | +534/−45 | +192/−66（64 hunk） | ✅ 已完成三方合并（56 hunk / +534/−45） |
| 2 | `components/pn_main/CMakeLists.txt` | +5/−5 | +6/−2 | ✅ 已合（BLE 源文件**故意不加**） |
| 3 | `main/CMakeLists.txt`（残留目录） | +6/−23 | +6/−2 | ⚠️ 仍是**空壳**（`SRCS ""`，163 B），建议下次同步删除（§15.5） |
| 4 | `CMakeLists.txt`（根） | +24/−13 | +7 | ✅ 已合；**故意不自动叠加** `sdkconfig.ble-turner` |
| 5 | `components/pn_core/include/pn_brand.h` | +3（`PN_DEVICE_MODEL`） | 版本号 | ✅ 取上游版本号 + 保留型号宏 |
| 6 | `components/pn_font/include/pn_font.h` | +18/−4 | +9 | ✅ 已合 |
| 7 | `components/pn_font/pn_font.c` | +30/−11 | +45/−18 | ✅ 已合（§10.3） |
| 8 | `components/pn_reader/pn_epub_app.c` | +26/−12 | +162/−93 | ✅ 已合（§10.2） |
| 9 | `components/pn_reader/pn_epub_page.c` | +8/−3 | +13/−7 | ✅ 已合 |
| 10 | `components/pn_reader/pn_reader_app.c` | +104/−12 | +146/−66 | ✅ 已合 |

> 证据：`UPSTREAM_136_DIFF.md:420-433`（10 文件判定）、`phase6_report.md:8-13`（合并提交与结果）。
> 另有 28 个"我们改过、上游没改"的文件（`device_usb_board.c`、`device_sleep.c`、`device_sleep_peripherals.c`、`device_power.c`、`device_ripple.*`、`device_card_presence.*`、`pn_font_zbank.*`、`pn_format/*`、`epdiy` 壳等），同步时**直接保留我方版本**（`UPSTREAM_136_DIFF.md:439-445`）。

### 10.1 `app_main.c`：+534 行补丁逐类清单

口径：`phase6_report.md:273-335`（57 hunk 全表）+ `hunk_table.md`。下表按**功能类别**归并，行号为当前文件。

| # | 类别 | 行数 | 位置 | 为什么 / 原理 | 上游对应 |
|---|---|---|---|---|---|
| A | **CloudZao 刷新路径**：`use_scan(FULL)`+`epd_poweron()`、`epd_hl_update_*`、换表与恢复、underrun 恢复 | ~60 | `app_main.c:859`、`:876-878`、`:918-1087` | 上游用 epdiy 原生引擎；本机把同一套 `pn_display` 抽象接到 CloudZao，并补"换表后必须归还指针" | 结构同、实现不同（`pn127/main/app_main.c:682-760`） |
| B | **hband 横条方案接线** | 20 | `app_main.c:903-906`、`:964-974` | 逻辑行切 12 带逐条局部刷新（`device_hband.h:21-24`），默认 `PN_HBAND_ENABLE=0` 冻结 | 上游无 |
| C | **菜单第 4 次整屏 GC16** | 6 | `app_main.c:704-710`、`:795-800`、`:826-834`、`:846`、`:1101-1103` | 菜单白纸残影只能整屏清（§11.4） | 只有 `mgmt_refresh_limit` 周期（`pn127/main/app_main.c:639`、`:682-695`） |
| D | **状态栏自动重绘** | 53+11 | `app_main.c:1569-1585`、`:4440-4441`、`:4487`、`:5755-5763`、`:5510-5516` | 数据变化只置脏位，空闲局部重绘（§11.5） | **完全没有**（`pn127/main/app_main.c` 中 `status_dirty`/`status_bar_present` 命中 0） |
| E | **RTIME 分段计时** | 107 | `app_main.c:498` 起（hunk H07）、`:960`、`:1075`、`:1091`、`:1108` 等多处 | 只记录不改路径，定位"翻页卡 0.5 s" | 无 |
| F | **SETUIDBG 观测点** | 7 | `app_main.c:785-790`、`:1110-1122`、`:5043-5051` | 记录真正推屏的变化框/驱动框/模式/序号 | 无 |
| G | **GLYPHDBG（字形诊断）** | 14 | `pn_font.c` 的 `glyph_stats`（§10.3）+ `pn_reader_app.c:65` 消费 | 命中/未命中/光栅耗时/字体流 IO | 无 |
| H | **VCOM**：config 默认 + 仅真标定时覆盖 | 4 | `app_main.c:5361-5371` | 见 §9.2 | 上游从 PMU 读 VCOM 且"读不到不推屏" |
| I | **EPUBDBG 打开链路诊断** | 8 | `app_main.c:24`（引入 `pn_epub_diag.h`）+ 全文 8 处 `EPUBDBG(` | 逐 step 打印，定位 `PN_CORRUPT=10` | 无 |
| J | **关机闪屏 + P1.3 脉冲** | 73 | `app_main.c:5276-5317`、`:5318-5335`、`:5425` | 上游 8 s 由 PMU 断 EN；本机等价实现（§11.6） | 只有 PMU 断 EN |
| K | **KEYMAP / 键角色** | 6 | `app_main.c:4605-4612`、`:4627-4639`、`:4822` | 见 §10.4、§11.1 | 角色映射不同 |
| L | **菜单区域预翻转删除** | 20 | `app_main.c:779-784` | 旋转归位后不再需要 180° 预翻转 | 上游从无该补丁 |
| M | **擦白预扫（折中方案 B）** | 8+18 | `app_main.c:141-142`、`:869-872`、`:1012-1028` | §11.7 | 无 |
| N | **书库翻页/管理页局部刷新** | 20 | `app_main.c:765-778`、`:1030-1039` | 只替换变化列表像素，避免整屏闪 | 有 `mgmt` 周期但无 `shelf_flip` |
| O | **诊断日志开关** | ~20 | `app_main.c:1664-1665`（LOCKDBG）、`:5322`（KEYDBG）、`pn_board_init.c:326`/`:332`（TOUCHDBG）、`pn_board_init.c:232`（COVERKEY） | 只读日志 | 无 |

**补丁完整性证据**：`shutdown_flash_scan/power_key_forced_off` 2/2、`status_dirty*` 16/16、`status_bar_present` 2/2、`menu_calls` 4/4、`SETUIDBG` 7/7、`RTIME` 106/106、`EPUBDBG` 8/8、`hband_turn` 6/6、`PN_CLEAN_WHITE_PASS` 4/4（`phase6_report.md:118-130`）。

### 10.2 `pn_reader_app.c` / `pn_epub_app.c` / `pn_epub_page.c`

| 文件 | 我们改了什么 | 位置/证据 | 为什么 | 影响 |
|---|---|---|---|---|
| `pn_epub_app.c` | ① 全程 `EPUBDBG` 埋点（open/state/source/structure/resume/index）② `source_structure` 失败也打印并 `return s` | `our_patches/components_pn_reader_pn_epub_app.c.diff` | 打开失败只报 `PN_CORRUPT=10`，无法定位阶段 | 诊断镜像可逐步定位；产品镜像无额外开销 |
| `pn_epub_app.c` | 与上游 v1.3.6 的竖排/缺图/进度口径合并 | `phase4/merge/components__pn_reader__pn_epub_app.c.final_vs_up.diff` | 上游新增竖排 | 两方功能共存 |
| `pn_epub_page.c` | 小改动（+8/−3）：装配期容错与诊断 | `phase4/merge/..._pn_epub_page.c.final_vs_up.diff`（3062 B） | 同左 | 不改变排版结果 |
| `pn_reader_app.c` | ① 深页解码检查点/恢复 ② 竖排 ③ 翻页分段计时与诊断 | `phase4/merge/..._pn_reader_app.c.final_vs_up.diff`（14115 B） | 上游 1.3.6 也加了深页恢复，双方合并 | 打开/翻页一致性 |

> **EPUB 容错真正的实现不在 reader 层，而在 `pn_format`**（我们改过、上游没改 → 零冲突）：
> - 缺失资源：非 spine 缺失 → 警告 + 跳过 + 压缩剔除；spine 缺失才失败（`pn_epub.c:108-109`）
> - `dc:identifier` 缺失：用 OPF 的 `unique-identifier` 补值并告警（`pn_epub.c:280-284`；上游只判存在性 `pn127/components/pn_format/pn_epub.c:235`）
> - 大小写不一致：ZIP 条目精确未命中时做 ASCII 大小写不敏感回退（`pn_epub.c:100-101`、`pn_zip.c:304`）
> - 实机验证：26 MB / 2512 章的《凡人修仙传》可正常打开（`docs/PORT_FIXES.md:43`）

### 10.3 `pn_font.c/h`：缓存键含 weight/clarity、不再清整库

| 项 | 上游 v1.2.7 | 本机 | 证据 |
|---|---|---|---|
| 位图缓存项 | `{cp,pixels,delta,left,top,width,rows,age,data[]}` | 追加 `int8_t weight, clarity` | `pn127/components/pn_font/pn_font.c:77`；`pn_font.c:84` |
| 改字重 | `e->weight=level; glyph_drop(e);`（**清空整库**） | 只改 `e->weight`，**不清库** | `pn127/components/pn_font/pn_font.c:169`；`pn_font.c:194-199` |
| 改清晰度 | `e->clarity=level; glyph_drop(e);` | 只改 `e->clarity`，不清库 | `pn127/components/pn_font/pn_font.c:176`；`pn_font.c:201-206` |
| 命中条件 | `cp && pixels && delta` | 追加 `weight==e->weight && clarity==e->clarity` | `pn_font.c:403` |
| 写入 | 不记录 | 记录 `weight/clarity`（含空白字形） | `pn_font.c:422`、`:439` |
| 诊断 | 无 | `pn_font_glyph_stats_t`（hit/miss/evict/loads/reads/raster_us/cmap_us/io_us/max_*） | `pn_font.h` 新增 14 行、`pn_font.c:111-113` |
| 为什么 | 改一次字重/清晰度就丢全库 → 下次翻页要对当前页所有字重新光栅（"翻页偶发卡 0.5 s"成因之一，`docs/PORT_FIXES.md:14`） | — |
| 原理 | 像素等价：LUT 与施加点不变（`clarity()` 在缓存写入前改写 `FT_Bitmap`，`pn_font.c:429`）；键含 clarity ⇒ 换档必然未命中 ⇒ 用新曲线重光栅；曲线是 4 张 256 项表（`pn_font.c:305-313`） | — |
| 影响 | 只光栅当前页用到的字；分页/断行位置不变 | `docs/PORT_FIXES.md:86-94` |

> **同步风险**：若上游将来把 `glyph_drop()` 加回来，行为仍正确（只是丢优化）；若上游改 `clarity_curve()` 而保留旧缓存键，必须重新核对。

### 10.4 其它文件

| 文件 | 改了什么 | 位置 | 为什么 | 影响 |
|---|---|---|---|---|
| `pn_ui/pn_key.c` / `pn_key.h` | ① 命中改为"三个独立感应点"（100/200/300 ±30）② 角色全局对调 `{KEY2,KEY1,KEY3}` ③ 管理页语义保持上游 | `pn_key.c:21`、`:24-30`；`pn_key.h:15-29` | 上游按 160 px 三等分，本机 200/300 落进中键（`pn_key.h:16-20`）；产品要求"左=确认/菜单" | 三键全部可用；`pn_key_management_command()` 语义不变（`pn_key.c:12-15`） |
| `pn_main/device_async.c` | ① 音量键事件映射 `UP→PN_KEY_1`、`DOWN→PN_KEY_3` 并打 `volkey=true` ② 输入任务每轮 `pn_volkey_poll()` ③ `bar_rails` 位段解包（竖排侧栏排除区） | `device_async.c:104-110`、`:139`、`:244-247` | 本机有音量键；竖排要排除左右状态栏带 | 音量键可翻页；竖排点侧栏不误翻页 |
| `pn_main/device_sleep.c` | 共享 INT（GPIO2）+ 定时复核浅睡；先读输入口释放 TCA 锁存再判定；唤醒源进出显式归还 | `device_sleep.c:4-5`、`:86-90`、`:136-140` | 上游把 TCA P0.5 当 SY_PGOOD（真 PG 在 P0.7）→ 锁屏睡眠无限重试（`docs/PORT_FIXES.md:22`）；GPIO2 与加速度计 INT 线与且被锁存 → 睡眠被拒（`:23`） | 电源键一次即可唤醒；不再假唤醒 |
| `pn_main/device_usb_board.c` | UTMI PHY 交接 + ANA_SW(GPIO36) + MSC 卸载/重挂 + 回调封装 | `device_usb_board.c:2-6`、`:75-119` | USB-C 二选一，从未切到 OTG → 电脑看不到盘（`docs/PORT_FIXES.md:31`） | U 盘可用；退出恢复 COM |
| `pn_main/device_wave.c` | GL16"同起点对齐"派生表（不动原表、不改相数） | `device_wave.c:45-90`、`:97-104` | 原 GL16 按"同一相结束"排列，旧字先描黑边、新字先空心 | 翻页更干净；派生表放 PSRAM（`device_wave.c:10`） |
| `pn_board_shim/pn_epd_timing.c` | CloudZao setter 直写 + prefill 192 + 开机 pclk 公式 | `pn_epd_timing.c:147-174`、`:191-201` | 上游用 `LcdLineTiming_t`，CloudZao 是扁平字段（`pico_lcd_config.c:1-10`） | 行长/帧率与上游同构 |
| `pn_ble_turner/pn_ble_turner_bridge.c` | 只保留桥接符号，BLE 功能整体关闭 | `pn_ble_turner/CMakeLists.txt:5-15` | 无 NimBLE、无上游 `device_ble.c`，风险高（`phase6_report.md:143-155`） | 蓝牙页签恒显示"未启用" |

---

## 11. 功能级差异（上游没有或行为不同）

### 11.1 屏下三键角色：左=确认/菜单、中/右=导航与翻页

| | 上游 v1.2.7 | 本机 |
|---|---|---|
| 命中几何 | `index = x / 160`，整屏宽三等分（中心 ≈80/240/400） | 三点：100/200/300，±30（`pn_key.c:24-30`） |
| 物理左 → 角色 | `KEY1`（返回/上一页） | **`KEY2`（确认/菜单）** |
| 物理中 → 角色 | `KEY2`（菜单） | `KEY1`（导航上/左、上一页） |
| 物理右 → 角色 | `KEY3`（确认/下一页） | `KEY3`（导航下/右、下一页，不变） |
| 映射代码 | `pn127/components/pn_ui/pn_key.c`（返回 `index`） | `pn_key.c:21` `static const int key_roles[3]={PN_KEY_2,PN_KEY_1,PN_KEY_3};` |
| 阅读正文菜单键 | KEY2 短按首页 / 长按锁屏 | 同（`pn_key_reading_middle()`，`pn_key.c:11`），但物理上是**左键** |
| 管理页语义 | KEY1 返回 / KEY2 首页 / KEY3 确认 | 不变（`pn_key.c:12-15`） |

**为什么**：本机三键是盖板下三个独立触摸点，间距 100 px（`config.h:82-86`），不是屏宽等分；产品定义"左键=确认/菜单"。
**原理**：命中先把 raw 映射成物理位置（0/1/2），再经 `key_roles[]` 换成产品角色键码，`app_main` 只处理角色码（`app_main.c:4639` 的 `KEYMAP` 日志同时打印物理槽位与角色）。
**影响**：三键都能用；`KEYMAP` 日志可复核物理↔角色是否装错。

### 11.2 音量键：P1.0/P1.1、400 ms 长按、300 ms 重复

| 项 | 值/行为 | 证据 |
|---|---|---|
| 读取 | TCA9555 **Port1 的 P1.0/P1.1**（`EPD_IO_VOL_UP 8` / `VOL_DOWN 9`），低有效 | `pn_volkey.c:49-55`、`:151-164` |
| 去抖 | 原始电平变化后 **25 ms** 稳定才承认 | `pn_volkey.c:57`、`:119` |
| 第一次长按重复 | 按住满 **400 ms** | `pn_volkey.c:58`、`:123` |
| 重复间隔 | **300 ms** | `pn_volkey.c:59`、`:140` |
| 短按 | 抬起时提交一次（未满 400 ms） | `pn_volkey.c:124-130` |
| 长按结束 | **不再补发**短按 | 同上注释 |
| 抬起沿 | 只在原始电平仍按下时重复，避免去抖窗口多翻一页 | `pn_volkey.c:133-136` |
| 读失败 | 保持上次状态 + 限频告警（60 s），绝不伪造按键 | `pn_volkey.c:154-160`、`:63` |
| 产品映射 | 音量+ → `PN_KEY_1`（上一页）、音量− → `PN_KEY_3`（下一页），`volkey=true` | `device_async.c:104-110` |
| 阅读内生效 | `key_act = volkey ? (key==PN_KEY_1?PREVIOUS:NEXT) : …` | `app_main.c:4822` |
| 轮询 | 触摸中 10 ms 一轮，等中断时 ≤50 ms | `pn_volkey.c:7-9` |
| 上游 | **无音量键** | — |

### 11.3 前光设置页（上游无此入口）

| 项 | 内容 | 证据 |
|---|---|---|
| 入口 | 设置根页第 3 行"前置光"（副标题"冷光 N% · 暖光 N%"）→ `SCREEN_FRONTLIGHT` | `pn_settings_ui.c:35`、`:296-298` |
| 页面 | 冷/暖两张卡片，各带 20 格亮度条（5%/格）+ 减/加按钮，两路独立 | `pn_settings_ui.c:405-451`、`:138-150` |
| 存储 | 内部状态目录 `frontlight.a/b` | `pn_light_prefs.h`、`pn_settings_ui.c:1766-1772` |
| 提交 | 写偏好成功后立刻 `pn_frontlight_set()`；失败回滚到已存值 | `pn_settings_ui.c:1942-1946` |
| 布局哈希 | `PNSET3`（因"新增前置光行"而升版） | `pn_settings_ui.c:1435` |
| **上游差别** | `pn127` 全仓 **无 `frontlight` 字样**、无 `pn_light_prefs.*`；设置枚举里没有 `SCREEN_FRONTLIGHT` | 已核对（全仓 `Select-String` 命中 0） |
| 影响 | 多一行设置 + 两个偏好文件；同步上游时 `pn_settings_ui.c`（上游 1.3.3/1.3.4 大改）会与本改动**同文件** | — |

### 11.4 菜单每 4 次呼出 GC16（上游靠周期 mgmt）

| 项 | 内容 | 证据 |
|---|---|---|
| 触发 | `menu_present` 由阅读菜单呈现置位，`present_panel()` 消费 | `app_main.c:4275`、`:795` |
| 计数 | `++menu_calls`，达到 `MENU_GC16_OPENS = 4` 升级为整屏 `MODE_GC16` 并归零 | `app_main.c:710`、`:796-800` |
| 为什么整屏 | 残影落在**未变化的菜单白纸**上，只清 `changed` 外接框会漏 | `app_main.c:830-834` |
| 与上游关系 | 上游用"管理页保洁周期"（6/8/12）；本机**两者都有**：周期 mgmt 仍在（`app_main.c:772-778`、`:840-853`），菜单只是新增第 4 次兜底 | `pn127/main/app_main.c:639`、`:682-695` |
| 归零条件 | 任何成功且非"选择性清理"的整屏 GC16 都把 `menu_calls` 归零 | `app_main.c:1101-1103` |
| 代价 | 每 4 次有一次约 1.3 s 整屏刷新（§15.1） | `docs/TODO_PERF.md:12` |

### 11.5 状态栏自动重绘（上游要等用户操作）

| 项 | 内容 | 证据 |
|---|---|---|
| 脏位 | `STATUS_DIRTY_CHARGING/BATTERY/CLOCK`（0x1/0x2/0x4） | `app_main.c:1569-1571` |
| 置位 | 数据源只比较前后快照并置位，绘制缓存**不参与**判定 | `status_dirty_note()`，`app_main.c:1581-1585` |
| 采样 | 电量/充电 **2 s**、时钟 **10 s** | `app_main.c:5510-5516` |
| 消费 | 空闲且无触摸/按键/未锁屏时 `status_bar_present()` 重绘顶部带 | `app_main.c:5755-5763` |
| 失败重试 | **1 s** 后重试 | `app_main.c:5757` |
| 带几何 | 顶部 **684×50** 逻辑带；旋转屏上横跨全部物理行，一次带刷新≈整行扫描 | `app_main.c:4440-4441`、注释 `:4435-4437` |
| 上游 | **无**（`pn127/main/app_main.c` 命中 0） | 已核对 |
| 影响 | 时间/电量分钟级自动更新；代价是定期一次窄带局部刷新 | — |

### 11.6 关机：8 s 长按 → 反色闪屏 + P1.3 脉冲（上游靠 PMU 断 EN）

| 项 | 内容 | 证据 |
|---|---|---|
| 触发 | 强制关机事件 `PMU_KEY_FORCE_OFF`，阈值 `PMU_KEY_FORCE_OFF_MS 8000`；主循环 **100 ms** 轮询 | `read_pico_pmu.h:183`、`app_main.c:5425` |
| 第一步 | `shutdown_flash_scan()`：DU 反色整屏（`front_fb ^= 0xFF`）+ 立即恢复；慢档（pclk<20）改用 8 相跟随表 | `app_main.c:5276-5317` |
| 第二步 | `pn_board_power_off_pulse()` → `epd_board_adapter_pwr_key_pulse_train()`：**P1.3 高/低各 100 ms × 15 次 ≈3 s** | `config.h:92-93`、`epd_board_adapter.c:650-663` |
| 顺序 | 先 `pn_power_hold_release()` 再发脉冲（否则保持任务会在脉冲中途把 P1.3 拉低），脉冲后重新断言 | `pn_board_power.c:23-33` |
| 重试 | 首轮通常已断电；若仍存活（USB 供电）再补一轮，然后如实报告 | `app_main.c:5325-5334` |
| 上游 | 8 s 由 CW32 PMU 直接断 EN | `pn_board_power.c:4-15` |
| 影响 | 无 PMU 也能真关机；代价是最多 ~3 s 脉冲 + 一次整屏反色（约 0.6 s） | — |

### 11.7 清残影前加一轮擦白（折中方案 B）

| 项 | 内容 | 证据 |
|---|---|---|
| 开关 | `PN_CLEAN_WHITE_PASS`，默认 **1** | `app_main.c:141-142` |
| 适用范围 | **仅**"定期自动 GC16 清理"：正文第 N 页的 direct-clean、管理页保洁（`mode==MODE_GC16 && !reading_exit && !deep_clean && panel_known`） | `app_main.c:869-872` |
| 不适用 | 手动整屏刷新、退出阅读、深清理、未知参考恢复 | `app_main.c:865-868` 注释 |
| 动作 | `epd_clear_area_cycles(epd_full_screen(), 1, 15)` → 约 **26 帧**（10 黑 + 13 白 + 3 保持）→ 再从白场显示目标帧 | `app_main.c:1013-1024` |
| 为什么必须从白场 | 擦白后 back_fb 参考失效；直接转换会让旧后缓冲与物理白场叠加 | `app_main.c:892-894` |
| 代价 | 约 **0.27 s**（`docs/PORT_FIXES.md:13`）；整次清理 1313 ms（`docs/TODO_PERF.md:12`） | — |

### 11.8 中文字体块缓存 72 槽（上游 4）

| 项 | 上游 v1.2.7 | 本机 | 证据 |
|---|---|---|---|
| 分块 DEFLATE 缓存槽 | **4** | **72** | `pn127/components/pn_font/pn_font_zbank.c:19`；`pn_font_zbank.c:22` |
| 每槽大小 | 32 KiB | 同 | `pn_font_zbank.c:38` |
| 常驻内存 | ≈128 KiB | **≈2.25 MiB（PSRAM）** | `pn_font_zbank.c:20-23`、`:15` |
| 为什么 | 常驻阅读字体解压后 2.25 MiB = 72 块；4 槽 LRU 在一页字集跨 4 块以上时会反复解压 → "翻页偶发卡 0.5 s" | `pn_font_zbank.c:20-21`、`docs/PORT_FIXES.md:14` |
| 原理 | 整库常驻 → 任意块首次解压后不再重解；解压暂存区 48 KiB 静态 | `pn_font_zbank.c:23`、`:49` |
| 影响 | 首屏后翻页稳定；PSRAM 多占 ~2.1 MiB | — |

### 11.9 BLE 翻页器：上游有、本机桥接关闭

| 项 | 上游 v1.3.6 | 本机 | 证据 |
|---|---|---|---|
| 组件 | `pn_ble_turner.c`（62,819 B）+ `pn_ble_decode.c`（15,386 B）+ NimBLE | 只编 `pn_ble_turner_bridge.c` | `phase6_report.md:146-155`、`pn_ble_turner/CMakeLists.txt:5-15` |
| 产品层 | `main/device_ble.c`（80,265 B） | 只有上游 `device_ble.h`（逐字节；`CONFIG_PN_BLE_TURNER` 未定义 → 全文 `static inline` no-op） | `phase6_report.md:108-113` |
| 调用点 | 真实扫描/配对/学习/单射频仲裁 | `app_main` 的 10 处 `pn_device_ble_*` 全部编译为空操作 | 同上 |
| 设置页 | 蓝牙页签可用 | 恒显示"未启用" | `phase6_report.md:152` |
| 构建 | 根 CMake 缺省自动叠加 | **不叠加**；要 BLE 需显式两个 `-D` | `CMakeLists.txt:6`、`:31` |
| 影响 | — | 无 BLE 翻页器；不引入 NimBLE 的 flash/RAM 开销 | — |

### 11.10 EPUB 容错（摘要）

| 场景 | 上游 v1.2.7 | 本机 | 证据 |
|---|---|---|---|
| manifest 声明但 ZIP 缺失（非 spine） | 直接失败 | 警告 + 跳过 + 压缩剔除 | `pn_epub.c:108-109` |
| 缺失的是 spine 项 | 失败 | 仍然失败（不降级） | 同上 |
| OPF 无 `dc:identifier` | 失败 | 用 `unique-identifier` 补值 + 警告 | `pn127/components/pn_format/pn_epub.c:235`；`pn_epub.c:280-284` |
| 大小写不一致 | 找不到 → 失败 | 精确 miss 时 ASCII 大小写不敏感回退 + 日志 | `pn_epub.c:100-101`、`pn_zip.c:304` |
| 重复 id（一缺一存） | 判重失败 | 缺失项剔除后不判重；两个真实资源冲突才失败 | `docs/PORT_FIXES.md:40` |
| 实测 | — | 26 MB / 2512 章可开 | `docs/PORT_FIXES.md:43` |

---

## 12. 参数总表（上游值 vs 本机值）

> "同"= 与上游逐字节一致；"—"= 上游无此参数。所有行都有源码证据。

| # | 参数 | 上游 v1.2.7 | 本机 | 证据（本机 / 上游） |
|---|---|---|---|---|
| 1 | 面板分辨率 | 1216×684 | 同 | `displays.c:78-85` / `E0470_DISPLAY` |
| 2 | UI 逻辑方向 | 1216×684 横 | **684×1216 竖** | `config.h:8-9` |
| 3 | 并行总线宽度 | 16 bit | **8 bit** | `displays.c:81` / `bus_width 16` |
| 4 | 总线速度参数 | 24 | **20** | `displays.c:82` / `bus_speed 24` |
| 5 | pclk | 18 MHz | **20 MHz** | `pn_board_init.c:46`、`:158-171` / `read_pico_init.c:22` |
| 6 | 行长（FULL） | ≈16 µs | **17 µs** | `pn_epd_timing.c:106-118` / `read_pico_epd_timing.c:92-95` |
| 7 | 帧行数 | 701 | 同 | `pn_epd_timing.c:39-41`、`:100` |
| 8 | 帧周期 | ≈11.2 ms（目标 11090 µs） | **11.917 ms** | `e0470_epaper_waveform.h:71` / 同 |
| 9 | 每相扫描 | 684×16 µs ≈10.9 ms | 684×17 µs = **11.6 ms** | `docs/TODO_PERF.md:11` |
| 10 | 相节拍上限 | — | `EPD_PHASE_HZ` **85**（11.76 ms） | `render_lcd.c:98-100` |
| 11 | prefill 行（FULL/FAST） | **32 / 64** | **192 / 192** | `pn_epd_timing.c:158` / `read_pico_epd_timing.c:144` |
| 12 | 欠载安全 pclk | — | **12 MHz** | `app_main.c:691-692` |
| 13 | LUT 容量 | 1 KiB（S3 uint32 布局） | **1 KiB（S31 字节 + 3 份移位副本）** | `epd_panel.c:34`、`lut.c:297-320` / `pn127/components/epdiy/src/render.c:348-351` |
| 14 | VCOM | **1290 mV** | **1200 mV** | `config.h:20` / `read_pico_init.c:23` |
| 15 | VCOM 校准范围 | 500..2500 mV（PMU 协议） | **1000..3000 mV** | `config.h:21-22` / `pmu_protocol_zh_cn.h:135` |
| 16 | VCOM 写寄存器 | 由板级写 | **0x04 后 0x03**（9 位 DAC，−10 mV/code） | `tps65185.c:67-78`、`epd_board_adapter.c:949-981` |
| 17 | VCOM 回读校验 | 无 | **3 次重试 + 逐字节比对** | `epd_board_adapter.c:946-981` |
| 18 | TPS 唤醒等待 | — | **4 ms**（≥1.8 ms 手册） | `config.h:19` |
| 19 | TPS PG 等待上限 | — | **200 ms**（1 ms/轮） | `epd_board_adapter.c:1042-1056` |
| 20 | TPS PG 寄存器判据 | — | `PG & 0xFA == 0xFA`，≤200 次 | `epd_board_adapter.c:1094-1102` |
| 21 | UPSEQ0/UPSEQ1 | — | **0xE4 / 0x55** | `epd_board_adapter.c:1027-1028` |
| 22 | TPS ENABLE | — | **0x3F** | `epd_board_adapter.c:1074` |
| 23 | TPS 上电总时长（实测） | — | **≈113 ms**（日志字段） | `app_main.c:1111` |
| 24 | 高压轨空闲保活 | — | **8 s** | `app_main.c:690`、`:1107` |
| 25 | GC16 相数（裁剪表） | 36 | 同 | `e0470_epaper_waveform.h:66` |
| 26 | GL16 相数（裁剪表） | 37 | 同 | `e0470_epaper_waveform.h:67` |
| 27 | GC16/GL16 相数（全表） | 48 / 48 | 同 | `e0470_epaper_waveform.h:43-44` |
| 28 | DU 相数 | 20 | 同 | `e0470_epaper_waveform.h:42` |
| 29 | 跟随 DU 相数 | 8（黑 7 / 白 8） | 同 | `e0470_epaper_waveform.h:78-81` |
| 30 | 8 灰表相数 | 30 / 30 | 同 | `e0470_epaper_waveform.h:52-53` |
| 31 | 波形裁剪参数 | erase 11 / sat 5 / white 0 / hold 3 | 同 | `e0470_epaper_waveform.h:62-65` |
| 32 | 局部刷新面积上限 | 45% | 同（动作确认面板 60%） | `app_main.c:720`、`:1065` / `pn127/main/app_main.c:590` |
| 33 | 管理页保洁周期 | 6/8/12（按档位） | 同 | `app_main.c:772-775` / `pn127/main/app_main.c:639` |
| 34 | 菜单 GC16 周期 | — | **每 4 次呼出** | `app_main.c:710` |
| 35 | 状态带高度 | — | **50 px**（684×50） | `app_main.c:4440-4441` |
| 36 | 电量采样间隔 | **5 s** | **2 s** | `app_main.c:5511` / `pn127/main/app_main.c:4852` |
| 37 | 时钟推进间隔 | 10 s | 10 s | `app_main.c:5512` |
| 38 | 状态带重试 | — | **1 s** | `app_main.c:5757` |
| 39 | 三键中心/容差 | 160 px 等分（80/240/400） | **100/200/300，±30** | `pn_key.h:21-25` / `pn127/.../pn_key.h:13` |
| 40 | 三键长按 | 600 ms | 600 ms | `pn_key.h:29` / 同 |
| 41 | 抬键空采样数 | 2 | 2 | `pn_key.c:37` |
| 42 | 键角色 | 左KEY1/中KEY2/右KEY3 | **左KEY2/中KEY1/右KEY3** | `pn_key.c:21` |
| 43 | 音量键去抖 | — | **25 ms** | `pn_volkey.c:57` |
| 44 | 音量键长按/重复 | — | **400 ms / 300 ms** | `pn_volkey.c:58-59` |
| 45 | 音量键事件队列 | — | **8** | `pn_volkey.c:60` |
| 46 | 前光 PWM 频率/位宽 | — | **20 kHz / 10 bit** | `pn_frontlight.c:25-27` |
| 47 | 前光输出上限 | — | **10%** 占空比 | `config.h:101` |
| 48 | 前光步进 | — | **5%** | `PN_LIGHT_STEP_PERCENT`（`pn_light_prefs.h`） |
| 49 | 字体块缓存槽 | **4**（128 KiB） | **72**（≈2.25 MiB PSRAM） | `pn_font_zbank.c:22` / `pn127/.../pn_font_zbank.c:19` |
| 50 | 字形缓存槽 | 1024 / 2048 | 同 | `pn_font.c:78-79` / 同 |
| 51 | 字形缓存键 | cp+pixels+delta | **+weight+clarity** | `pn_font.c:403` |
| 52 | 擦白预扫帧数 | — | **26 帧 ≈0.27 s** | `app_main.c:1013-1024` |
| 53 | 全刷总耗时（实测） | — | **1313 ms**（clear 905 + 48 相 557） | `docs/TODO_PERF.md:12` |
| 54 | 单页 GL16 耗时（实测） | — | **≈640 ms**（scan 500 + prepare 140） | `docs/TODO_PERF.md:10` |
| 55 | 相间额外开销（实测） | — | **+1.9 ms/相** | `docs/TODO_PERF.md:11` |
| 56 | 三键区上沿 | `PN_KEY_AREA_TOP 1300` | 同 | `pn_key.h:15` |
| 57 | SD 引脚 | — | CLK24/CMD25/D0-3 20-23 | `config.h:104-109` |
| 58 | USB 模拟开关 | — | **GPIO36**（高=USJ，低=OTG） | `config.h:57`、`device_usb_board.c:49` |
| 59 | 关机脉冲 | PMU 断 EN | **P1.3 100 ms × 15 ≈3 s** | `config.h:92-93`、`epd_board_adapter.c:650-663` |
| 60 | 强关阈值 | 8000 ms（PMU） | **8000 ms**（本机自己执行） | `read_pico_pmu.h:183` |
| 61 | 电源保持复检 | — | **5 s**（断言重试 200 ms×10） | `pn_power_hold.c:49-50`、`:68` |
| 62 | 分带条数（冻结） | — | **12**（`PN_HBAND_ENABLE=0`） | `device_hband.h:14-24` |
| 63 | 水波纹弧形带数 | — | **8** | `pn_ripple.h:15` |
| 64 | 相步长（分带错相） | — | **1 相** | `device_ripple.h:12` |
| 65 | 差分布局 | 1PPB（1 像素 1 字节） | 同 | `docs/WHITE_PUSH_PROGRESS.md:91-98` |

---

# 三、维护

## 13. 如何同步上游新版本（操作手册）

### 13.1 前置：先锁定"我们是谁"

```powershell
cd D:\deepseek\pico_nano-metalio-eink4-plus
git tag pre-sync-<新版本>
# 记录基线（编译 + 尺寸）
$env:IDF_PATH='D:\esp\v6.1.1\v6.1.1\esp-idf'
$env:IDF_TOOLS_PATH='D:\esp\tools'
$env:IDF_PYTHON_ENV_PATH='D:\esp\tools\python\v6.1.1\venv'
$env:ESP_ROM_ELF_DIR='D:\esp\tools\esp-rom-elfs\20260528'
idf.py build | Tee-Object -FilePath build_baseline_<日期>.log
```

### 13.2 取上游源码（排除 `releases/`）

上游仓库 3.3→4.0 GB，其中 208 个 `releases/*` 是签名固件镜像，同步时**必须排除**（`UPSTREAM_136_DIFF.md:456`）。只取：

```
main/  components/  CMakeLists.txt  sdkconfig*.defaults  sdkconfig.ble-turner  cmake/  assets/  tools/  docs/  tests/  simulator/
```

### 13.3 三方合并 10 个文件

```powershell
git merge-file -L UPSTREAM-NEW -L BASE-OLD -L OUR-PORT merged.c base_old.c our_port.c
```

| # | 文件 | 合并注意点 |
|---|---|---|
| 1 | `components/pn_main/app_main.c` | **最高风险**。以"上游新版为底 + 重贴我方 +534"做；冲突核心是 `present_panel()`（`app_main.c:859-1124`）。我方 14 个 hunk 与上游区间重叠（`phase6_report.md:98-100`）。合并后核对：`menu_calls` 的 `!selective_clean` 守卫、`status_dirty` 消费、VCOM 覆盖条件、`full_gc16` 换表、`hband` 分支、`PN_CLEAN_WHITE_PASS` 条件 |
| 2 | `components/pn_main/CMakeLists.txt` | 别丢我方源文件；**故意不加** `device_ble.c` / `bt` / `pn_ble_turner` 依赖（§11.9） |
| 3 | `main/CMakeLists.txt` | 建议**直接删除**该残留目录（`SRCS ""`） |
| 4 | 根 `CMakeLists.txt` | 保留"不自动叠加 `sdkconfig.ble-turner`"（`CMakeLists.txt:3-9`）；`-O2` 名单按实际存在的组件裁剪（`:46-52`） |
| 5 | `pn_core/include/pn_brand.h` | 取上游版本号 + 保留 `PN_DEVICE_MODEL` |
| 6 | `pn_font/include/pn_font.h` | 保留 zbank + `pn_font_glyph_stats_*`，与上游回退链 API 共存 |
| 7 | `pn_font/pn_font.c` | 保留"键含 weight/clarity、不清整库"（§10.3）；若上游又加 `glyph_drop()`，以本机为准 |
| 8 | `pn_reader/pn_epub_app.c` | 保留 `EPUBDBG` 埋点；上游竖排/缺图/进度口径照收 |
| 9 | `pn_reader/pn_epub_page.c` | 小；以上游为主，保留我方容错 |
| 10 | `pn_reader/pn_reader_app.c` | 竖排 + 深页恢复双方都有，注意别重定义 |

**判定口径**：以 `git merge-file` 冲突标记为准，不要凭"我记得我改过"；合并后逐条 grep 我方标记符号（`phase6_report.md:118-130` 的表可直接当 checklist）。

### 13.4 保护我们自定义的部分

| 资产 | 实际位置 | 保护方式 | 为什么 |
|---|---|---|---|
| `pn_board_shim`（整组件） | `components/pn_board_shim/` | 上游没有 → **整目录保留** | 承接 `read_pico_*`/PMU/TPS/TCA/触摸/前光/音量键 |
| 其中 `pn_frontlight.c`、`pn_volkey.c` | `pn_board_shim/` | 同上（**不是独立组件**） | 本机独有硬件 |
| 其中 `pn_epd_timing.c`、`pn_board_init.c` | `pn_board_shim/` | 保留我方位（CloudZao setter、prefill 192、旋转/波形/前光初始化顺序） | 与 CloudZao 驱动耦合 |
| `pn_epd_cloudzao`（整组件） | `components/pn_epd_cloudzao/` | 整目录保留；**不要**用上游 `epdiy` 覆盖 | S31 RISC-V；上游是 Xtensa 汇编 |
| `epdiy` 壳 | `components/epdiy/` | 保留壳（转发头 + `pn_epd_compat.c`） | 让 `#include "epdiy.h"` 不必改 |
| `pn_light_prefs.c/.h` | `components/pn_storage/` | 保留（**不是独立组件**）；注意上游 `pn_storage/CMakeLists.txt` 的 SRCS 冲突 | 前光偏好 |
| `pn_ble_turner_bridge.c` | `components/pn_ble_turner/` | 保留桥接；启用 BLE 按文件头四步走 | 见 §11.9 |
| `device_wave.c`、`device_ripple.c`、`device_hband.c`、`device_frame.c`、`pn_font_zbank.c`、`pn_edc`、`pn_scan` | 各自组件 | 上游没改 → 保留我方版本 | 与帧布局/水波纹强耦合 |
| `config.h`（板级常量） | `components/pn_epd_cloudzao/config.h` | 本机真值，任何同步都**不得覆盖** | 全部硬件参数 |

### 13.5 同步后的验证

编译双构建（BLE 关/开）+ 实机跑 §14 全表 + 对齐报告（除"10 冲突 + 我方自有 + 独有组件"外与上游逐字节一致）。

---

## 14. 回归清单（改动后必测）

> 顺序按"翻车代价"排。每项给出**判据**与**该看哪行日志**；无法自动化的项必须实机做。

| # | 项 | 判据 | 看什么 |
|---|---|---|---|
| 1 | 编译（BLE 关） | `0 error`；仅 3 条既有告警 | `phase6_report.md:194-197` |
| 2 | 编译（BLE 开，可选） | 同上；不引入 NimBLE 相关错误 | `idf.py -DPN_BLE_TURNER_BUILD=ON …` |
| 3 | 开机 → 首页 | 3 s 内出图、无花屏/竖条 | `PN_SCAN boot scan FULL @20MHz prefill=192`、`display 684x1216` |
| 4 | 局部刷新 | 设置页点选只刷变化框，无镜像错位 | `SETUIDBG … drv=…`、`MENUDBG` |
| 5 | 四档翻页 | 直接/高清/极速/水波纹都正常；水波纹逐带推进 | `Present mode=…`、`RIPDBG band=…` |
| 6 | 水波纹残影 | 翻 20 页无矩形/细纹残留（LUT 布局回归） | 目视 + `RIPDBG skipped` |
| 7 | 清残影 | 第 N 页触发擦白 + GC16，白底不返灰 | `CLEAN: white pass`、`clean waveform=full-gc16 phases=48` |
| 8 | 菜单 | 连呼 4 次触发整屏 GC16，计数归零；前 3 次局部 | `MENUDBG count=4 … gc16=1` |
| 9 | 状态栏 | 时间/电量分钟级自动更新；不闪整屏 | `status_dirty` 置位→`status_bar_present` |
| 10 | 前光 | 设置→前置光：冷/暖各 0–100% 步进 5%，物理上限 10% | `FLDBG cool=… warm=…` |
| 11 | 三键 | 左=确认/菜单、中=上一页、右=下一页；长按 600 ms | `COVERKEY raw=(100,1600) key=0`、`KEYMAP` |
| 12 | 音量键 | 短按翻一页；长按 400 ms 起连翻（300 ms/次） | `VOLKEY key=up event=long-repeat` |
| 13 | 锁屏/唤醒 | 电源键一次唤醒；锁屏后**不自动跳首页**（§15.2） | `LOCKDBG`、`WAKEKEY` |
| 14 | 关机 | 长按 8 s → 反色闪屏 → ~3 s 脉冲后断电 | `KEYDBG force_off`、`SHUTDOWN flash timing`、`pulse attempt=1` |
| 15 | USB | 进 U 盘电脑可见；退出恢复 COM | `USBDBG: usb mux=OTG (GPIO36=0)` |
| 16 | EPUB | 大书可开、进度续读；坏包给出阶段日志 | `EPUBDBG step=…` |
| 17 | TXT | 打开/翻页/跳转/竖排 | `Present mode=…`、`profile phase=` |
| 18 | VCOM | 日志显示来源与校验结果 | `VCOMD source=config mv=1200`、`set mv=… ok=1` |
| 19 | 字体缓存 | 改字重/清晰度后翻页不卡；字体块缓存命中 | `GLYPHDBG`、`profile phase=font.*` |
| 20 | 对齐报告 | 除白名单外与上游逐字节一致 | `sha1` 对照 |

**禁止项**

- 不得覆盖 `config.h`（硬件参数）。
- 不得把 `releases/`、`simulator/`、`tests/` 产物混进固件构建。
- 不得在未实机验证前宣称"已对齐上游"（编译通过 ≠ 面板正确）。

---

## 15. 已知坑与限制

### 15.1 相间开销 1.9 ms/相（每页比理论慢 ~70 ms）

| 项 | 内容 |
|---|---|
| 现象 | 单页 GL16（37 相）实测 **≈640 ms**（scan 500 + prepare 140），理论 37×11.6 = **430 ms**（`docs/TODO_PERF.md:10`） |
| 每相 | 实测 **13.5 ms** vs 理论 11.6 ms → **+1.9 ms/相**（`docs/TODO_PERF.md:11`） |
| 成因 | 驱动按 `EPD_PHASE_HZ 85`（11.76 ms）做相节拍 `pace_phase()`（`render_lcd.c:146-153`、`:237-239`）：每相"等 prefill → 等 deadline → 起扫 → 等 feed → 等 frame_done"，PSRAM 供数抖动与两核调度吃掉差额 |
| 已排除 | ①prefill 太小（32→192 无改善，`docs/TODO_PERF.md:13`）②相数用错（日志确认 37 相、start=7）③对齐逻辑未运行 |
| 剩余候选 | ①pclk 20→24 MHz（**已验证无收益**，`docs/PORT_FIXES.md:54`）②放宽相节拍（每相最多 −1.9 ms）③换更短波形（掉画质）④全刷不再走 78 帧 clear |
| 影响 | 翻页 ~0.6 s/页、整屏清理 1.3 s。功能不受影响，属性能债 |

### 15.2 锁屏后偶发自动跳首页（已定位为 USB 复位 0x17，非固件问题）

| 项 | 内容 |
|---|---|
| 现象 | 锁屏后偶发直接回首页（未稳定复现） |
| 怀疑 | 触摸 INT 误唤醒：GPIO2 是 TCA INT# 与加速度计 INT1 的**线与**开漏线，任何一方拉低都触发 |
| 现有防护 | arm 前清四种挂起（GPIO/TCA/加速度计/电平）；共享 INT 低可能只是 TCA 锁存，先读输入口释放再判定（`device_sleep.c:100-109`）；唤醒源退出显式归还（`:86-90`） |
| 兜底 | 改为"触摸唤醒只亮锁屏"（或关掉触摸唤醒，只留电源键） |
| 证据 | `docs/PORT_FIXES.md:53` |

### 15.3 BLE 未启用

见 §11.9。风险：**上游 1.3.6 的招牌功能缺失**。因为 `device_ble.h` 的 no-op 内联，`app_main` 的 10 个调用点是"编译期空操作"，不拖慢运行期（`phase6_report.md:108-113`）。启用步骤见 `pn_ble_turner_bridge.c` 文件头四步。

### 15.4 测试覆盖不足（无 CI / 无单测）

| 项 | 现状 | 风险 |
|---|---|---|
| CI | 无 | 编译回归全靠人工 `idf.py build` |
| 单元测试 | 上游 `tests/host/*` 未移植 | 排版/字体/EPUB 解析改动只能实机验证 |
| 仿真器 | 上游 `simulator/*` 未移植 | UI 布局回归无自动截图对比 |
| 诊断靠日志 | `SETUIDBG`/`RTIME`/`EPUBDBG`/`LOCKDBG`/`KEYDBG`/`COVERKEY`/`RIPDBG` | 只能"人手看串口" |
| 建议 | 先补"编译 + 冒烟脚本"，再补 `pn_key`/`pn_device_wave`/`pn_font` 三个纯逻辑模块的主机单测 | — |

### 15.5 其它已知偏差 / 技术债

| 项 | 影响 | 证据 |
|---|---|---|
| `pn_board_init.c:148` 注释写"当前 2000 mV"，实际 `config.h:20` 是 1200 | 误导后来者 | 已在此记录 |
| `main/` 残留空壳组件（`SRCS ""`，163 B） | 与上游同名文件产生假冲突 | `main/CMakeLists.txt`、`UPSTREAM_136_DIFF.md:426` |
| 触摸低功耗是空实现 | 深睡电流偏高 | `pn_board_init.c:320-334`、`docs/PORT_FIXES.md:51` |
| 体感翻页（SC7A20H）未接驱动 | 死开关 | `docs/PORT_FIXES.md:49` |
| OTA 缺公钥（`CONFIG_PN_OTA_PUBLIC_KEY_HEX` 为空） | 无线升级不可发布 | `phase6_report.md:255` |
| 行尾/大小写 | 上游 `tools/*.py` 为 LF，本仓部分 CRLF | 逐字节对齐会永远非空 |
| README 的 `ESP_ROM_ELF_DIR` 与实测环境不一致 | 换机器时链接失败 | `README.md:87` vs `phase6_report.md:180` |

---

## 16. 附录：证据索引与复现命令

### 16.1 本文引用的关键源码位置

| 主题 | 文件:行 |
|---|---|
| 旋转 | `.../epdiy/epd_panel.c:46`；`.../epdiy/highlevel.c:171-203` |
| S4/S5 | `.../epdiy/highlevel.c:325-361` |
| leading skip | `.../epdiy/output_lcd/render.c:134-163`、`:354-373`；`pn_board_init.c:137`；`app_main.c:986-988` |
| LUT 布局 | `.../epdiy/output_common/lut.c:297-320`、`:359-376`；`device_ripple.c:53-77` |
| 波形表 | `e0470_epaper_waveform/include/e0470_epaper_waveform.h:42-81`；`.../waveforms/my_waveform.c:22-30`、`:128-136` |
| 时序 | `pn_board_shim/pn_epd_timing.c:33-46`、`:106-118`、`:132-138`、`:158` |
| VCOM | `pn_board_shim/tps65185.c:67-78`；`.../panel/epd_board_adapter.c:940-981`；`app_main.c:5361-5371` |
| TPS 上电 | `.../panel/epd_board_adapter.c:1007-1110` |
| 引脚 | `pn_epd_cloudzao/config.h:39-57`、`:82-101` |
| 三键 | `pn_ui/pn_key.c:21-30`；`pn_board_init.c:186-282` |
| 音量键 | `pn_board_shim/pn_volkey.c:49-164` |
| 前光 | `pn_board_shim/pn_frontlight.c:21-65` |
| USB | `pn_main/device_usb_board.c:47-119` |
| 刷新决策 | `pn_main/app_main.c:791-1124` |
| 关机 | `app_main.c:5276-5335`；`pn_board_power.c:23-33` |
| 字体缓存 | `pn_font/pn_font.c:78-84`、`:394-403`；`pn_font_zbank.c:20-23` |
| EPUB 容错 | `pn_format/pn_epub.c:100-109`、`:280-284`；`pn_zip.c:304` |
| 复位原因码 | `esp32s31/rom/rtc.h`（ROM 原码）+ `$IDF/components/esp_system/port/soc/esp32s31/reset_reason.c:19-73`（映射） |

### 16.2 上溯材料

| 文件 | 内容 |
|---|---|
| `docs/PORT_FIXES.md` | 移植期问题-根因-修复表 |
| `docs/TODO_PERF.md` | 性能实测与已排除项 |
| `docs/LUT_CONTRACT.md` | LUT 契约对照（S3 vs CloudZao） |
| `docs/CHECKLIST_127.md` | 组件级对齐清单（epdiy 1/35 一致） |
| `D:\deepseek\UPSTREAM_136_DIFF.md` | 上游 v1.2.7→v1.3.6 全量差异与 10 冲突判定 |
| `D:\deepseek\our_patches\phase6_backup\phase6_report.md` | app_main 三方合并全过程（R1–R8 裁决、hunk 归属） |
| `D:\deepseek\our_patches\phase6_backup\hunk_table.md` | 57 个 hunk 的逐条归属 |
| `D:\deepseek\our_patches\phase5_backup\phase5_report.md` | 设置/UI 层同步报告 |
| `D:\deepseek\our_patches\phase4_backup\phase4_report.md` | 阅读器/字体层同步报告 |

### 16.3 复核命令

```powershell
# 我方 vs 上游 1.2.7 的 10 冲突文件判定
& $py D:\deepseek\pn136\oursdiff3.py

# app_main 三方合并复现
& $py D:\deepseek\our_patches\phase6\tools\hunks.py <a.c> <b.c> out.diff 2
& $py D:\deepseek\our_patches\phase6\tools\resolve.py      # R1..R8 断言
& $py D:\deepseek\our_patches\phase6\tools\attrib.py       # 重生成 hunk_table.md

# 关键常量现场核对
Select-String -Path components\pn_epd_cloudzao\config.h -Pattern 'EPD_VCOM_MV|TOUCH_VK|EPD_IO_|FL_'
Select-String -Path components\pn_main\app_main.c -Pattern 'MENU_GC16_OPENS|RAILS_IDLE_MS|STATUS_BAND_HEIGHT'
Select-String -Path components\pn_ui\pn_key.c -Pattern 'key_roles'
```

---

*本文由代码与既有报告逐条核对生成；所有行号对应提交 `0e7d9c4`。若后续合并导致行号漂移，请以符号名（函数/宏）为锚点重新定位。*
