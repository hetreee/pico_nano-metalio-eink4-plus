import io

P = r'D:\deepseek\pn_port\docs\WHITE_PUSH_PROGRESS.md'
s = io.open(P, encoding='utf-8').read()

add = '''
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
| 差分缓冲内容 | `(to << 4) \\| from`，**全保真灰阶**（0x0F 表示黑←白） |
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
'''

if '关键更正' not in s:
    s = s.rstrip() + '\n' + add
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', '关键更正' in io.open(P, encoding='utf-8').read())
