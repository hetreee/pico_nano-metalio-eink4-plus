import io

P = r'D:\deepseek\pn_port\docs\WHITE_PUSH_PROGRESS.md'
s = io.open(P, encoding='utf-8').read()

add = '''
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
'''

if 'ripple 引擎的最终判定' not in s:
    s = s.rstrip() + '\n' + add
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ripple 引擎的最终判定' in io.open(P, encoding='utf-8').read())
