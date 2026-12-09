# 白推（8bpp 差分）移植进展与结论

日期：2026-12-04
分支：`stable-0224`
最后提交：`abef86f`

## 一、目标

在 CloudZao RISC-V 驱动上启用 pico_nano 的 4bpp→8bpp 差分（白推 / 波纹所需），
开关：`epd_set_diff_8bpp(bool)`（默认关闭，行为与原生一致）。

## 二、已实现（全部已提交）

| 组件 | 位置 | 说明 |
|---|---|---|
| `interlace_4bpp_line_scalar()` | `render.c` | 4bpp to/from → 8bpp 交错，格式 `(to<<4)\|from`；实测 `d=15 out1=0f` ✅ |
| 开关 API | `render.c` / `epdiy.h` | `epd_set_diff_8bpp()` / `epd_get_diff_8bpp()` |
| 差分分支 | `render.c: epd_difference_image_base()` | 开关为真时逐行调用交错函数，行步长 `fb_width` |
| 行宽切换 | `render_context.c: get_buffer_params()` | 开关为真 → `bytes_per_line = area.width` |
| 8bpp lookup | `lut.c: calc_epd_input_8bpp_1k()` | 4 像素/字节输出；`find_lut_functions` 按开关选用 |
| 早期开关 | `pn_board_init.c` | 已尝试放在 `read_pico_init()` 开头（无改善） |

## 三、验证过的中间态（可复现）

| lookup 实现 | 画面 | 结论 |
|---|---|---|
| `epd_input[j] = p[0]`（透传） | 启动图可辨（抖动） | 2bpp 输出格式正确 |
| 4 像素 `(p>>6)&3` | 首页结构可辨（位级错乱） | 数据流正确 |
| 4 像素 `(p>>4)&3` | 首页清晰可辨（叠加旧帧） | 8bpp 差分驱动生效 |
| 二值化 `(p>>4)?3:0` | 整屏发黑 | **`p>>4` 恒为 0** |
| 硬编码 `bytes_per_line=width` | 竖线由左侧移到右侧 | 步长在渲染路径上生效 |

## 四、结论：唯一未解问题

> **写入 8bpp 的缓冲，与渲染线程 lookup 读取的缓冲不是同一块。**

证据：
- `p[k] >> 4` 几乎恒为 0（读到的是 1bpp 数据或空白）
- 但步长改变会影响画面结构 → 说明渲染线程确实按 `bytes_per_line` 取行
- 开关时序已排除（提前到 init 开头无变化）

## 五、下一步（明确、约 20 行）

1. 读 `output_lcd/render_lcd.c`：确认 `ptr_start` 的来源
   ```c
   get_buffer_params(ctx, &bytes_per_line, &ptr_start, &min_y, &max_y, &_ppB);
   const uint8_t* ptr = ptr_start + bytes_per_line * (l - min_y);
   ```
2. 确认 `ptr_start` 指向哪块缓冲（`a->diff`？`st->difference_fb`？还是 framebuffer 偏移）
3. 让 8bpp 生成写到**那块**缓冲上（当前写在 `interlaced` 参数 = `a->diff` / `difference_fb`）
4. 打开开关验证：期望首页清晰、无噪点

## 六、当前设备状态

- 固件：可用（8bpp 关闭，正常显示、可读书）
- 代码：`D:\deepseek\pn_port`，分支 `stable-0224`，提交 `abef86f`
- 回退点：任意提交均可 `git checkout` + 重新编译刷机

## 七、调试经验（避免重复踩坑）

| 坑 | 结论 |
|---|---|
| 在热路径加 `ESP_LOGW` | 会撑爆 4KB 预处理线程栈 → 硬崩 |
| 一次性日志 | 开机瞬间打完，抓不到 → 改用全局变量 + 周期日志 |
| 把日志放事件分支/主循环 | 空闲不执行 / 被长任务占住 → 用独立任务 |
| 改 `highlevel.c` 与 `pn_board_init.c` 多处 | 易改坏结构 → 每次只改一处，立即编译验证 |
| 打开开关后花屏/发黑 | 一步 `/dev/null` 即可回退：把开关改回 `false` 重新刷 |

---

## 八、关键更正（2026-12-04）

**之前“CloudZao 把 4bpp 差分压缩成 1bpp 掩码”的判断是误读。**

源码证据（`output_common/render_context.c: get_buffer_params`）：

```c
if (mode & MODE_PACKING_1PPB_DIFFERENCE) {
    *bytes_per_line = area.width;   /* 1216 B/行 = 1 字节/像素 */
    width_divider = 1;
}
```

以及差分函数中的寻址：

```c
uint32_t offset = y * fb_width / 2;          /* 4bpp 帧的行偏移 */
_epd_interlace_line(..., interlaced + offset * 2, ...);   /* ×2 = width 字节/行 */
```

### 结论

| 项 | 更正后 |
|---|---|
| `1PPB` 含义 | **1 Pixel Per Byte**（1 像素 1 字节），不是 1 bit/像素 |
| 差分缓冲内容 | `(to << 4) \| from`，**全保真灰阶**（0x0F 表示黑←白） |
| 是否需要自造 8bpp 层 | **不需要**，数据本来就在 |
| 白推是否可能 | **可能**，取决于应用层选择刷新档位/波形，而不是差分层 |

### 对已做工作的处置

| 代码 | 处置 |
|---|---|
| `interlace_4bpp_line_scalar()` | 保留（功能正确，可作为工具函数） |
| `epd_set_diff_8bpp()` 开关 | 保留但**默认关闭**（打开会与现有查找器冲突） |
| `calc_epd_input_8bpp_1k()` | 保留作参考，**不使用** |

### 正确的白推实现路径

1. 差分数据无需改动（已是全保真）
2. 关键在 `device_ripple.c`：`pn_device_ripple_begin_ex()` 是否被调用、`active.armed` 是否为真
3. 用**计数器 + 已在验证的日志位置**观察 `armed / select` 的调用情况
4. 应用层 `present_panel` 的档位映射：

```c
if(ripple_turn) profile = ripple_clean ? PN_REFRESH_GC16 : PN_REFRESH_GL16;
else if(crisp_turn || fast_turn) profile = PN_REFRESH_GL16;
```

### 下一步清单

- [ ] 给 `pn_device_ripple_begin_ex` / `pn_device_ripple_select` 加计数器
- [ ] 在 application 层周期性输出计数（用能出日志的位置）
- [ ] 翻页观察 `armed` / `selected` 是否为真
- [ ] 若 `armed=0`：查应用层为何不进入 ripple 分支（档位/条件）
- [ ] 若 `armed=1` 但 `select` 未调用：查 `--wrap` 是否生效（已验证过一次）

---

## 九、2026-12-04 晚间结论：ripple 引擎的最终判定

### 实测数据

| 信号 | 值 | 含义 |
|---|---|---|
| `RIPSTAT: arm` | 8 | 翻 8 次，应用层**每次都 arm 了 ripple** |
| `RIPSTAT: sel` | 0 | ripple 引擎**从未被选中** |
| 单独开启 `--wrap` 后 | **花屏** | 选中后波纹表驱动结果错误 |

### 三行证据合起来说明

1. **应用层正常**：`present_panel` → `pn_device_ripple_begin_ex()` 被调用（arm=8）
2. **钩子通道正常**：`--wrap=find_lut_functions` 已确认被调用（`sel` 变化、`--wrap` 生效）
3. **卡点在表语义**：`ripple_build()` 按相位重放生成的 LUT 与 CloudZao 扫描时序不匹配 → 花屏

### 结论

> 白推/波纹无法通过“配置 + 钩子”实现，必须移植 epdiy 的**波形相位 + 扫描模型**
> （见 `docs/RIPPLE_PORT.md` 的 S1–S5 计划）。

### 已被证伪的路线（不要重复）

| 路线 | 结果 |
|---|---|
| 直接开 `--wrap` | 花屏 |
| `ripple_lookup` 全段委托驱动 | 花屏 |
| 自造 8bpp 差分 + 自造 lookup | 灰/黑（且差分层本就全保真，属重复劳动） |
| `MODE_FORCE_NO_PIE` | 花屏/崩溃 |
| 把开关提前到 init 开头 | 无变化 |
| 硬编码 `bytes_per_line` | 画面变化但不可用 |

### 设备当前可用状态

- 显示：原生刷新 + 原生波形（`E0470`），8bpp 开关关闭
- 阅读：TXT / EPUB 正常
- 已知问题：菜单残影（靠周期全刷控制）、无白推特效

### 后续可做的（不碰驱动）

1. 残影：周期全刷阈值调优（应用层）
2. 图片页加载速度（降采样 + 预取）
3. 锁屏 + GPIO 唤醒
4. 长按电源键关机
