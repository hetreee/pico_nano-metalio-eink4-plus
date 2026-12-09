# pico_nano · Metalio E-INK 4.7 Plus (ESP32-S31) 移植

把 [pico_nano](https://github.com/windssea/pico_nano)（v1.3.6）完整移植到「无名 Metalio E-INK 4.7 Plus」硬件（ESP32-S31 + 1216×684 墨水屏），保留 pico_nano 的全部界面、设置、阅读与显示效果。

## 技术来源

| 来源 | 用途 |
|---|---|
| [pico_nano](https://github.com/windssea/pico_nano) v1.3.6 | 应用层：阅读器、书库、设置、UI、排版、字体 |
| [CloudZao Metalio-E-INK4](https://gitee.com/cloudzao/metalio-e-ink4-plus) | 显示驱动（epdiy 分支）、板级硬件适配参考 |
| ESP-IDF **v6.1.1** | 框架与工具链 |
| FreeType 2.14.3 / expat / zlib / littlefs / miniz | 三方组件（随仓库） |

许可证：Apache License 2.0（沿用上游）。详见 [LICENSE](LICENSE)。

## 系统分层

### 1. 硬件层

| 器件 | 用途 |
|---|---|
| ESP32-S31 | 主控（RISC-V，16MB Flash + PSRAM） |
| TPS65185 | 墨水屏电源 PMIC（VCOM/VSH/VSL/VGH/VGL） |
| TCA9555 | I²C IO 扩展（电源键、音量键、盖板键、其它控制） |
| PCF8563 | RTC（时间） |
| BQ27220 | 电量计（电压/电流/SOC） |
| CX25601N | 充电管理（在位/充电状态） |
| FT6336U | 触摸控制器（含屏下盖板键） |
| YX6016N | 前光（冷/暖双路 PWM） |
| 面板 E0470A14-AF | 1216×684 电子墨水屏，8-bit 并口 |

### 2. 驱动层

| 模块 | 技术 |
|---|---|
| 显示 | epdiy（CloudZao 分支），含本项目补丁：旋转常量、区域刷新掩码、S31 1KiB LUT 布局、leading skip、行时序 |
| 前光 | LEDC PWM（GPIO6 冷 / GPIO7 暖，20 kHz，占空比上限 10%） |
| I²C | 共享总线（TPS65185 / TCA9555 / PCF8563 / BQ27220 / CX25601N / FT6336U） |
| 触摸 | FT6336U 驱动 + 盖板键 raw 坐标识别（y≈1600, x=100/200/300） |

### 3. 中间层

| 模块 | 技术 |
|---|---|
| 波形/差分 | `epd_hl`：GL16/GC16/DU 相循环、差分图、白推账本 |
| 行时序 | `pn_epd_timing`：pclk/行长/CKV 求解（20 MHz、17 µs/行） |
| 板级适配 | `pn_board_shim`：电源保持、PMU 后端、按键/音量键/前光/触摸桥接 |
| 存储 | journal（A/B 双槽 + CRC32）+ littlefs 分区（`/data`、`/assets`、`/wallpaper`） |

### 4. 应用层（pico_nano）

| 组件 | 职责 |
|---|---|
| `pn_reader` | 阅读器（TXT/EPUB、竖排、分页、进度） |
| `pn_library` | 书库、封面、目录分页 |
| `pn_personalization` | 设置页 V2、排版面板、壁纸、字体管理、状态栏 |
| `pn_ui` / `pn_widgets` | 控件与绘制 |
| `pn_text` / `pn_font` / `pn_freetype` | 排版与字形（含压缩字体块缓存） |
| `pn_format` | EPUB/TXT 解析（含缺失资源容错） |

### 5. 交互层

| 输入 | 说明 |
|---|---|
| 屏下三键（触摸） | 左=确认/菜单、中=导航上/阅读上一页、右=导航下/阅读下一页 |
| 音量键 | 上/下移动 + 阅读翻页（长按连续） |
| 电源键 | 短按锁屏/唤醒、长按 8 秒关机（闪屏提示） |
| 触摸手势 | 翻阅、菜单、模拟原厂手势 |

## 主要功能

- 四档翻页：直接 / 高清 / 水波纹 / 极速；周期清残影（6/14/24 页）
- 时间、电量、充电状态自动刷新（状态栏局部重绘）
- 锁屏、浅睡、电源键唤醒；8 秒长按关机（屏幕闪烁提示）
- 前置光：冷/暖独立调节（0–100%，5% 步进，持久化）
- USB 传输（U 盘模式，需切 USB 模拟开关）
- EPUB 容错（缺失资源、无 identifier、大小写不一致均可打开）
- 设置 V2（页签式）、竖排阅读、字体回退链、书架 16 槽、目录分页

## 编译

```powershell
# 环境（示例）
$env:IDF_PATH='D:\esp\v6.1.1\esp-idf'
$env:IDF_TOOLS_PATH='D:\esp\tools'
$env:IDF_PYTHON_ENV_PATH='D:\esp\tools\python\v6.1.1\venv'
$env:ESP_ROM_ELF_DIR='D:\esp\tools\esp-rom-elfs\20241011'

idf.py build
```

产物：`build/pico_nano.bin`

## 刷机

### 进入下载模式

长按电源 8 秒关机后 → 按住 AI 键 + 短按电源 2 秒 → 松开。
屏幕无反应即已进入 ROM 下载模式（此时可被 esptool / 网页烧录识别）。

### 网页刷机（推荐）

1. 打开 https://burner.cloudzao.com/zh/registry
2. 选择 **Metalio E-Ink4 Plus**
3. 点「烧录本地固件」，选择合并镜像，**烧录起始地址 0x0**
4. 首次刷本固件建议开启「烧录前整片擦除」（会清空书籍与设置）；从本固件升级时关闭以保留数据

本地：

```
esptool --chip esp32s31 --port COMx -b 460800 write-flash `
  0x2000 build\bootloader\bootloader.bin `
  0x8000 build\partition_table\partition-table.bin `
  0xf000 build\ota_data_initial.bin `
  0x20000 build\pico_nano.bin
```

整片合并镜像（网页刷机用，地址 0x0）：

```
esptool --chip esp32s31 merge_bin -o merged.bin `
  --flash_mode dio --flash_size 16MB --flash_freq 80m `
  0x2000 build\bootloader\bootloader.bin `
  0x8000 build\partition_table\partition-table.bin `
  0xf000 build\ota_data_initial.bin `
  0x20000 build\pico_nano.bin
```

## 文档

- [docs/PORT_FIXES.md](docs/PORT_FIXES.md) —— 已完成修复的根因与做法
- [docs/A_PLAN_SWITCH.md](docs/A_PLAN_SWITCH.md) —— 移植切换记录（历史）

## 已知问题

- BLE 翻页器：上游 v1.3.6 功能，当前保留为桥接（未启用）
- ~~睡眠唤醒后偶发自动跳回首页~~ **已定位**：USB 串口连接复位(0x17)，纯电池不复现，非固件问题

## 致谢

- [windssea/pico_nano](https://github.com/windssea/pico_nano) 作者
- [CloudZao](https://gitee.com/cloudzao) 官方硬件与驱动参考
- Espressif ESP-IDF
