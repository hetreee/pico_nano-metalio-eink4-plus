# 横条逐条翻页（edcbook「横条」式）

日期：2026-12-07（分支 `a-plan`）
范围：**只改应用层**（`components/pn_main`），驱动 `pn_epd_cloudzao`、设置页、NVS 均未改动。

## 1. 做什么

把「水波纹」档（`PN_REFRESH_RIPPLE` / `PN_REFRESH_RIPPLE_REVERSE`，GL16 普通翻页）从原相位错开引擎
换成 edcbook 的「横条」：**逻辑行等分 N 条，逐条单独下发一次局部刷新**，每条带之间让出 CPU，
全部条带成功后做一次 `back_fb` 回写。原相位错开实现（`device_ripple.c` + `lcd_set_phase_diff_hook`
链路）**完整保留**，由 `PN_HBAND_ENABLE`/`pn_device_hband_enable()` 选择。

GC16 清残影翻页（`PN_REFRESH_RIPPLE_CLEAN*`）仍走原相位错开引擎——本路径只按 GL16 + 白推实现。

## 2. 文件与函数

| 文件 | 内容 |
|---|---|
| `components/pn_main/device_hband.h` | 新增：`pn_device_hband_refresh()`、`pn_device_hband_enable()`、`PN_HBAND_ENABLE/COUNT/PHASE_LIMIT`、结果结构 |
| `components/pn_main/device_hband.c` | 新增：条带循环（差分一次、逐带列掩码驱动、条间 `vTaskDelay(1)`、结束整帧回写、`RIPPLE_BAND` 日志） |
| `components/pn_main/device_ripple.c` | 新增 `pn_device_ripple_white_prepare()`：条带路径共用的账本记账 + 白推改写（引擎的 `ghost_prepare` 未动） |
| `components/pn_main/device_ripple.h` | 声明上者，补 `<stddef.h>` |
| `components/pn_main/app_main.c` | `present_panel()`：新增 `hband_turn` 判定与 `else if(hband_turn)` 下发分支；引擎 arm 加 `!hband_turn` 条件 |
| `components/pn_main/CMakeLists.txt` | SRCS 增加 `device_hband.c` |

## 3. 关键实现点

1. **一次差分，各带共用**：`epd_difference_image_cropped(front, back, 整屏, ...)` 只算一次；每条带只把
   自己那一段物理列写进 `hl->dirty_columns`，`hl->dirty_lines` 全标（逻辑横带横跨全部 684 条物理行），
   再调用驱动的公开入口 `epd_draw_base()` 下发。带外像素被行掩码屏蔽为保持，不驱动。
2. **为什么不用裸 `epd_hl_update_area`/`_full`**：驱动 `epd_difference_image_base()` 的 crop 只限制行，
   交错计算仍按整行全宽（`render.c:724-731`），而 `_full` 只“或入”区域列、不清掉差分标记的其它列；
   逻辑横带的 crop 覆盖全部物理行，于是第一个带就会把全屏变化列都驱动一遍（横条效果消失）。
   因此条带路径自己算差分、自己给列掩码——等价于「应用层局部刷新封装」，仍是公开 API，未改驱动。
3. **帧布局**：板级帧 = 「物理行 683−逻辑x、物理列 逻辑y」（`device_frame.c` 成对半字节转换），
   所以逻辑行 `y0..y1` 的横条正好是物理列 `[y0,y1)`。
4. **白推**：`pn_device_ripple_white_prepare()` 先把本次变过色的像素记入残影账本，再把「账上且目标/参考都是纯白」
   的参考半字节临时改黑，差分即成 `0→15`（原 GL16 该迁移约 18 个纯白相、无黑相）；整帧回写后自然恢复为白。
5. **失败处理**：任一条带返回错误即停，不做回写，并把账本置为不完整（`pn_device_ripple_ghost_forget()`），
   下一次显示按现有机制从白场整屏重建。

## 4. 耗时口径（重要）

实测基线（`docs/TODO_PERF.md`）：单页 37 相 GL16 ≈ 500 ms，即**每相 ≈ 13.5 ms**。

驱动每相都会把全部 684 条物理行走一遍时钟：`render.c:382` 把 `lines_total` 设为
`epd_lcd_get_display_lines()`（`lcd_driver.c:225`，值在 `epd_lcd_init` 固定，没有运行期改高的接口），
`render_lcd.c:480-495` 对区域外的行只填 0 **但仍逐行推送**。逻辑横带旋转后横跨全部物理行，
所以**一条带的耗时 ≈ 一整屏同相数扫描**，与带高无关：

```
每带 ≈ 37 相 × 13.5 ms ≈ 500 ms（前导跳过 start≈7 时 ≈ 30 相 ≈ 405 ms）
总计 ≈ N × 每带
```

| N | 每带行数 | 预计总计 |
|---|---|---|
| 8 | 152 | ≈ 3.3–4.0 s |
| 12（默认）| 101/102 | ≈ 4.9–6.0 s |
| 16 | 76 | ≈ 6.5–8.0 s |

想低于 1 s 只能：`PN_HBAND_COUNT` 降到 2（≈1 s）、`PN_HBAND_ENABLE=0` 退回相位错开（37+7 相 ≈ 0.6 s）、
或把 `PN_HBAND_PHASE_LIMIT` 设为 6 左右（12×6 相 ≈ 0.97 s，但每条带迁移走不完，灰阶/残影受损）。

## 5. 日志

```
I (1234) pn_hband: RIPPLE_BAND 1/12 y=0..100 rows=101 cols=0..100 result=0 band_ms=431
...
I (6123) pn_hband: RIPPLE_BAND done 12 bands=12 rows=101..102 phases=37 skip_phases=7 scanned=12 push_px=0 total_ms=5120 result=0
I (6124) pn_main: Present mode=5 reason=ripple-band body=1 ...
```

无变化的带有 `skip=1`，不扫描。

## 6. 上机验证

```
idf.py -p COMx flash monitor | Select-String "RIPPLE_BAND|reason=ripple"
```

1. 设置 → 翻页方式 = 水波纹；打开正文，翻页。
2. 期望：屏幕自上而下（上一页时自下而上）一条条横带依次换字，条与条之间有肉眼可见的先后；
   日志出现 N 行 `RIPPLE_BAND i/N` 与一行 `RIPPLE_BAND done N`，`Present ... reason=ripple-band`。
3. 残影：连续翻页后，曾在页面上出现过的纯白区域应保持白（白推），无整屏黑闪。
4. 回退：`PN_HBAND_ENABLE=0` 重编译 → 回到相位错开（日志 `reason=ripple`，`RIPPLE_BAND` 不再出现）。
