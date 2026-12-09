import io

P = r'D:\deepseek\pn_port\docs\LUT_CONTRACT.md'
s = io.open(P, encoding='utf-8').read()

s += '''
## 8. M1 结论（已核实）

`build_*_lut(lut, phases, frame)` 的实现为：

```c
uint8_t data[16][4];
changed_only_phase(data, phases, frame, false);   // 只取第 frame 相
EpdWaveformPhases phase = *phases;
phase.luts = (const uint8_t*)data;
build_1ppB_lut_S3_VE_1k(lut, &phase, 0);
```

即：

- `frame` = **相序号**
- 每次调用**独立无状态**，可任意取相
- 因此 LUT 生成层面**完全可复用**，不需要移植 epdiy 的 LUT 代码

## 9. 真正的阻塞点：驱动执行模型

| 模型 | epdiy（原生） | CloudZao（本机） |
|---|---|---|
| 一次刷新执行 | **一相** | **整段波形序列**（0..N 一次跑完） |
| 相位由谁推进 | 应用层 ripple 引擎逐 tick 推进 | 驱动内部状态机 |

白推要求“每次只跑一相、由应用逐相推进”。用单相表去驱动整段扫描，
每个相都会被当成最后一相执行 → **花屏**（已两次复现）。

## 10. M2 目标（修正后）

不是移植 LUT，而是给驱动增加“**单相执行**”能力：

1. 在扫描函数定位“按相循环”的位置
2. 新增可选参数/开关：只执行指定相（默认行为保持不变）
3. 用单相表 + `rip_sel>0` 验证不花屏
4. 通过后由 ripple 引擎接管相位推进

## 11. 风险评估

- 改动集中在扫描循环，默认路径不受影响 → 可回退
- 若驱动内部对“相”有隐式假设（如每相都重载行数据），需一并核对
'''

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('doc updated')
