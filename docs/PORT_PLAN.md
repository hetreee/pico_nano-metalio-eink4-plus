# 完整移植 pico_nano 到无名科技 4.7 Plus —— 实施状态与下一步

> 上游：https://github.com/windssea/pico_nano（Apache-2.0）
> 工程：`D:\deepseek\pn_port`（已 git 化，remote `upstream` 已配置）

---

## 1. 已完成的验证性成果（全部真机跑过）

| 模块 | 数据 |
|---|---|
| 面板 | E0470A14-AF，原生 1216×684，4bpp，stride 608 |
| VCOM | −1290 mV（实测） |
| 波形 | 7 张表 CRC 全对 |
| 刷新实测 | GC16 608 / GL16 603 / DU 273 / RIPPLE 248 ms |
| 白推 | (15,15) HOLD→ERASE，每模式 RAM 复制后打补丁 |
| 局刷→全刷 | 24 次触发，fail=0 |
| 扫描旋转 | nx=y，ny=683−x（三标记验证） |
| 阅读器 | EPUB 3328 条目/2913 章打开成功、首屏、翻页 |
| 触摸 | FT6336U（chip 0x64），上/下滑翻页，左右过滤 |
| 进度记忆 | 重启回到原页 ✅ |
| 预渲染 | `pn_epub_app_prefetch()` 接入，翻页 3.78 s → ~1 s |
| 打开加速 | `last_book.txt` 快速路径 |

## 2. 完整移植的架构（已定稿）

```
上游保持不动
  components/epdiy        12 个 C 文件 → 已作为 pn_epd_pico 编译通过 ✅
  components/pn_*         22 个组件已抽取（含 freetype/jpeg/expat/zlib/littlefs）
  main/                   60 个文件已抽取（app_main.c 422 KB）
  read_pico 板级层        9 个头 + 714 行 board 实现已抽取

我们唯一替换点
  EpdBoardDefinition 的 11 个钩子（pn_epd_pico_board.c）
    poweron / poweroff / set_vcom / measure_vcom → 调 tps65185.c（已在树内）
    get_temperature                              → 返回 21.0
    init / deinit                                → 交给上游 read_pico_epd_init_lcd
    set_ctrl / gpio_*                            → TCA9555 + 直连 GPIO
```

**关键结论**：上游板级层用 FCA9555 + SY7636A（本机没有），所以 `poweron/poweroff` 不能复用；但 TPS65185 驱动在树内可复用，因此只需重写这 4 个电源钩子。

## 3. 下一步：写 `pn_epd_pico_board.c`（约 150 行）

```c
static void board_init(uint32_t row_width);
static void board_deinit(void);
static void board_set_ctrl(epd_ctrl_state_t *state, const epd_ctrl_state_t *const in);
static void board_poweron(epd_ctrl_state_t *state);
static void board_poweroff(epd_ctrl_state_t *state);
static void board_measure_vcom(epd_ctrl_state_t *state);
static void board_set_vcom(int vcom_mv);
static float board_temperature(void);

const EpdBoardDefinition epd_board_metalio = {
    .init = board_init, .deinit = board_deinit, .set_ctrl = board_set_ctrl,
    .poweron = board_poweron, .poweroff = board_poweroff,
    .measure_vcom = board_measure_vcom, .set_vcom = board_set_vcom,
    .get_temperature = board_temperature,
    .gpio_set_direction = NULL, .gpio_read = NULL, .gpio_write = NULL,
};
```

实现顺序（每段三轮复审：逻辑 → 编译 → 需求对照）：
1. `temperature` / `gpio_*`（空实现返回错误）——先让编译过；
2. `set_vcom` / `measure_vcom`——复用 tps65185；
3. `poweron` / `poweroff`——验证过的时序；
4. `init` / `deinit` / `set_ctrl`——接上游 `read_pico_epd_init_lcd`。

## 4. 之后：编 `app_main.c`

- 在 `main/CMakeLists.txt` 追加 `REQUIRES`；
- 第一阶段排除 Wi-Fi 传书 / OTA / 睡眠模块；
- 缺符号逐个补（预期集中在 `device_*` 对 `read_pico_*` 的调用）；
- 里程碑：**pico_nano 主界面出现在屏幕上**。

## 5. 跟随上游更新的流程

```bash
cd D:\deepseek\pn_port
git fetch upstream
git merge upstream/main     # 冲突只可能在 main/CMakeLists、根 CMakeLists
idf.py build && 刷机验证
```

我们的改动都在新文件（`pn_board_shim/`、`pn_epd_pico_board.c`、`sdkconfig.defaults`、`partitions.csv`），上游不会覆盖。

## 6. 设备与回滚

| 项 | 位置 |
|---|---|
| 当前固件（测试外壳版） | `pn_port\build\pn_port.bin` |
| 静态灰阶稳定版 | `release\m1-clean-2026-12-02\` |
| 三风格翻页版 | `release\m2-recipe-2026-12-02\` |
| 原厂 16 MiB 备份 | `backup\metalio_plus_16m_20261202.bin` |

刷机命令（app 4 MB @0x10000）：
```
esptool --chip esp32s31 --port COM6 -b 460800 write-flash --flash-mode dio \
  --flash-size 16MB --flash-freq 80m \
  0x2000 bootloader.bin 0x8000 partition-table.bin 0x10000 pn_port.bin
```
