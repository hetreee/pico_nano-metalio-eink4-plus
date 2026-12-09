# pico_nano 1.2.7 全量对照清单

上游：`D:\deepseek\pn127`（v1.2.7, abd22db）
本仓：`D:\deepseek\pn_port`（分支 sync-127）

## 一、组件对照

| 组件 | 上游文件数 | 本仓文件数 | 一致度 | 说明 |
|---|---|---|---|---|
| `cst836u` | 6 | 0 | 缺失 | 我们的触摸适配（FT6336U → cst836u_read） |
| `e0470_epaper_waveform` | 13 | 13 | 一致 |  |
| `epdiy` | 35 | 9 | 部分一致 1/35 | CloudZao RISC-V 驱动（上游为 Xtensa 汇编，无法用于 S31） |
| `fca9555` | 7 | 0 | 缺失 | 上游 IO 扩展器（本机为 PCA9555，已在 shim 内实现） |
| `pn_cjson` | 4 | 4 | 一致 |  |
| `pn_core` | 18 | 18 | 部分一致 17/18 |  |
| `pn_display` | 7 | 7 | 一致 |  |
| `pn_expat` | 180 | 180 | 一致 |  |
| `pn_font` | 14 | 14 | 一致 |  |
| `pn_format` | 23 | 23 | 一致 |  |
| `pn_freetype` | 747 | 747 | 一致 |  |
| `pn_image` | 11 | 11 | 一致 |  |
| `pn_jpeg` | 640 | 640 | 一致 |  |
| `pn_library` | 65 | 65 | 一致 |  |
| `pn_littlefs` | 118 | 118 | 一致 |  |
| `pn_personalization` | 36 | 36 | 一致 |  |
| `pn_qr` | 6 | 6 | 一致 |  |
| `pn_reader` | 75 | 75 | 一致 |  |
| `pn_spng` | 264 | 264 | 一致 |  |
| `pn_storage` | 52 | 52 | 一致 |  |
| `pn_text` | 8 | 8 | 一致 |  |
| `pn_transfer` | 13 | 13 | 一致 |  |
| `pn_ui` | 9 | 9 | 一致 |  |
| `pn_update` | 3 | 3 | 一致 |  |
| `pn_widgets` | 18 | 18 | 一致 |  |
| `pn_zlib` | 255 | 255 | 一致 |  |
| `pwm_audio` | 5 | 0 | 缺失 | 上游音频（本机未使用） |
| `read_pico` | 24 | 0 | 缺失 | 我们的板级 shim（pico_board_shim）提供 read_pico_* 接口 |
| `read_pico_pmu` | 15 | 0 | 缺失 | 我们的 PMU 适配（TPS65185） |
| `sc7a20h` | 7 | 0 | 缺失 | 上游加速度计（本机未使用） |
| `sy7636a` | 6 | 0 | 缺失 | 上游 PMIC 驱动（本机为 TPS65185，暂不需要） |

## 二、main/ 与 pn_app/ 对照

- 上游 `main/` 文件数：62
- 本仓 `pn_app/` 文件数：61

上游 main 文件清单（需逐项确认功能是否已在本仓实现）：

- `CMakeLists.txt`
- `Kconfig.projbuild`
- `app_main.c`
- `device_async.c`
- `device_async.h`
- `device_card_presence.c`
- `device_card_presence.h`
- `device_follow.c`
- `device_follow.h`
- `device_font_stack.c`
- `device_font_stack.h`
- `device_frame.c`
- `device_frame.h`
- `device_identity.c`
- `device_identity.h`
- `device_online.c`
- `device_online.h`
- `device_ota.c`
- `device_ota.h`
- `device_ota_boot.c`
- `device_power.c`
- `device_power.h`
- `device_refresh.c`
- `device_refresh.h`
- `device_ripple.c`
- `device_ripple.h`
- `device_sd.c`
- `device_sd.h`
- `device_sleep.c`
- `device_sleep.h`
- `device_sleep_peripherals.c`
- `device_sleep_peripherals.h`
- `device_test_console.c`
- `device_test_console.h`
- `device_text.c`
- `device_text.h`
- `device_time.c`
- `device_time.h`
- `device_time_pmu.c`
- `device_touch_wake.c`
- `device_touch_wake.h`
- `device_transfer.c`
- `device_transfer.h`
- `device_transfer_http.c`
- `device_transfer_http.h`
- `device_upload_storage.c`
- `device_upload_storage.h`
- `device_usb.c`
- `device_usb.h`
- `device_usb_board.c`
- `device_usb_radio.c`
- `device_usb_radio.h`
- `device_wave.c`
- `device_wave.h`
- `device_wifi.c`
- `device_wifi.h`
- `device_wifi_probe.c`
- `device_wifi_probe.h`
- `device_workbench.c`
- `device_workbench.h`
- `idf_component.yml`
- `transfer_assets.h`

## 三、顶层资源与构建

- `partitions.csv`：一致
- `sdkconfig.defaults`：不同/缺失
- `CMakeLists.txt`：不同/缺失
- `assets/`：上游 0 文件 / 本仓 323 文件
- `tools/`：上游 81 文件 / 本仓 263 文件
- `docs/`：上游 0 文件 / 本仓 15 文件

## 四、上游 main/ 硬件接口面（迁移评估）

- 上游 main 源文件数：31
- 依赖的硬件接口种类：32

### 接口分组

- `read_pico_*`：21 个（板级：EPD/SD/PMU/IO 扩展器/触摸）
- `epd_*`：11 个（驱动：初始化、刷新、区域更新、扫描与电源）

### read_pico_* 清单

- `read_pico_accel_read` × 1
- `read_pico_deinit` × 4
- `read_pico_epd_set_pclk` × 4
- `read_pico_epd_use_scan` × 12
- `read_pico_fca9555` × 5
- `read_pico_init` × 1
- `read_pico_pmu_cmd` × 3
- `read_pico_pmu_drain_events` × 2
- `read_pico_pmu_get` × 7
- `read_pico_pmu_poll` × 3
- `read_pico_pmu_ready` × 2
- `read_pico_pmu_report_ready` × 1
- `read_pico_pmu_take_key_short` × 2
- `read_pico_pmu_take_key_wakeup` × 2
- `read_pico_pmu_vcom_get` × 1
- `read_pico_rails_on` × 1
- `read_pico_sd_get_info` × 6
- `read_pico_sd_remount` × 2
- `read_pico_sd_sync` × 1
- `read_pico_sensor_sleep` × 2
- `read_pico_sensor_wake` × 1

### epd_* 清单

- `epd_clear` × 6
- `epd_ctrl_state` × 1
- `epd_draw_base` × 1
- `epd_full_screen` × 2
- `epd_hl_update_area` × 4
- `epd_hl_update_area_full` × 5
- `epd_hl_update_screen_from_white` × 6
- `epd_hl_update_screen_full` × 5
- `epd_poweroff` × 1
- `epd_poweron` × 6
- `epd_set_vcom` × 1

### 迁移结论

上游 1.2.7 的应用层（main/，62 文件）依赖的硬件面 = `read_pico_*` + `epd_*`。
本仓已在 `pn_board_shim` 提供 `read_pico_*` 的 S31 实现，驱动侧为 CloudZao（`epd_*` 接口同名）。
因此**应用层可以直接迁移上游 main/**，需要做的是补齐接口差异，而不是重写应用。

### 迁移步骤（下一步）

1. 新建组件 `pn_main`，复制上游 `main/` 全部源文件
2. 暂时停用 `pn_app`（避免 `app_main` 重复定义）
3. 编译，收集 undefined symbol 列表
4. 逐个补齐：优先用 `pn_board_shim` 已有实现，缺的按 S31 重写
5. 编译通过 → 刷机验证 → 提交
