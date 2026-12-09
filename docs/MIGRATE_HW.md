# 完整移植最后一步：把硬件实现搬进 pn_board_shim

> 目标：`pn_board_shim` 不再依赖 `pn_epd`，两套 epdiy 不再冲突。
> 依据：已读完 `epd_board_adapter.c` 的电源时序（第 864–1010 行）。

## 必须迁移的三块

### A. TPS65185 上电时序（源：epd_board_adapter.c:864）

```
1. 总线恢复；VBORDER(GPIO37) 拉低
2. 置 ctrl：PWRUP 低 + WAKEUP 高（经 TCA9555 写 P0，掩码 CFG_P0_TPS_OUT_MASK）
3. delay EPD_TPS_WAKEUP_DELAY_US（4 ms）
4. tps_probe(port) 失败即退出
5. 读 REVID（TPS_REG_REVID）
6. 写 UPSEQ0=0xE4、UPSEQ1=0x55
7. 置 PWRUP + VCOM_CTRL 高（上升沿启动升压）
8. 轮询 TCA P0 的 PWRGOOD 位，超时 200 ms
9. 写 ENABLE=0x3F
10. 写 VCOM：值 = vcom_mV / 10；reg4 = (value & 0x100) >> 8，reg3 = value & 0xFF
11. 轮询 TPS PG 寄存器直到就绪
12. 置 XOE 高（使能面板扫描）
失败路径：读 INT1/INT2/PG/P0 打印诊断，返回失败
```

### B. TCA9555 读写（源：pca9555.c）

需要的最小 API：
```c
esp_err_t tca_read_input(uint8_t port, uint8_t *val);      // port 0/1
esp_err_t tca_write_output(uint8_t port, uint8_t val);
esp_err_t tca_configure(uint8_t port, uint8_t cfg, uint8_t out);
```
引脚定义（本机）：P0.0 VCOM_CTRL、P0.1 PWRUP、P0.2 WAKEUP、P0.7 PWR_GOOD、P1.2 TP_RST、P1.3 PWR_PULSE、P1.7 POWER。

### C. FT6336U 复位（源：read_pico_tp_rst 语义）

```c
esp_err_t touch_reset(void);   // TCA P1.2 拉低 ≥5 ms → 拉高 → 等 300 ms
```

## 迁移后 shim 的依赖

```
pn_board_shim
  ├── tps65185/tps65185.c     ← 从 pn_epd 复制（纯 I2C 驱动，无 epdiy 类型）
  ├── tca9555.c（新写，~60 行）
  └── tps_power.c（新写，~150 行，实现上面的 A 序列）
```

移出：`REQUIRES pn_epd` → 只保留 `epdiy`（pico_nano 版）。

## 待办清单（严格顺序）

| # | 任务 | 验收 |
|---|---|---|
| 1 | 复制 `tps65185.c/h` 到 shim | 编译过 |
| 2 | 写 `tca9555.c`（端口读写 + 引脚常量） | 编译过 |
| 3 | 写 `tps_power.c`（A 序列 12 步） | 编译过 |
| 4 | `pn_board.c` 的 poweron/poweroff 改调新实现 | 编译过 |
| 5 | 移除 `REQUIRES pn_epd` | 冲突消失 |
| 6 | 补 `sc7a20h.h` 空实现（IMU） | 错误归零 |
| 7 | 链接 → 刷机 → 看主界面 | **里程碑** |

## 已知常量（勿改）

| 项 | 值 |
|---|---|
| VCOM | −1290 mV（幅值 1290） |
| TPS 唤醒等待 | 4000 µs |
| PWRGOOD 超时 | 200 ms |
| UPSEQ0 / UPSEQ1 | 0xE4 / 0x55 |
| ENABLE | 0x3F |
| I2C | 端口 1，SDA=GPIO0，SCL=GPIO1，100 kHz |
| TCA9555 地址 | 0x20（可回退 0x24/0x21–0x27） |
| TPS65185 地址 | 0x68 |

## 当前构建状态

- 错误数：6（两套 epdiy 冲突 5 处 + `sc7a20h.h` 缺失 1 处）
- 迁移完成后预期归零，进入链接
