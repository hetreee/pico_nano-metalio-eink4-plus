import io
import os
import re
import collections

UP = r"D:\deepseek\pn127\main"
DOC = r"D:\deepseek\pn_port\docs\CHECKLIST_127.md"

api = collections.Counter()
files = 0
for cur, _, fs in os.walk(UP):
    for f in fs:
        if not f.endswith(".c"):
            continue
        files += 1
        t = open(os.path.join(cur, f), encoding="utf-8", errors="replace").read()
        for m in re.finditer(r"\b(read_pico_[a-z0-9_]+|epd_[a-z0-9_]+)\s*\(", t):
            api[m.group(1)] += 1

lines = ["", "## 四、上游 main/ 硬件接口面（迁移评估）", ""]
lines.append(f"- 上游 main 源文件数：{files}")
lines.append(f"- 依赖的硬件接口种类：{len(api)}")
lines.append("")
lines.append("### 接口分组")
lines.append("")
rp = sorted(k for k in api if k.startswith("read_pico_"))
ep = sorted(k for k in api if k.startswith("epd_"))
lines.append(f"- `read_pico_*`：{len(rp)} 个（板级：EPD/SD/PMU/IO 扩展器/触摸）")
lines.append(f"- `epd_*`：{len(ep)} 个（驱动：初始化、刷新、区域更新、扫描与电源）")
lines.append("")
lines.append("### read_pico_* 清单")
lines.append("")
for k in rp:
    lines.append(f"- `{k}` × {api[k]}")
lines.append("")
lines.append("### epd_* 清单")
lines.append("")
for k in ep:
    lines.append(f"- `{k}` × {api[k]}")

lines += ["", "### 迁移结论", ""]
lines.append("上游 1.2.7 的应用层（main/，62 文件）依赖的硬件面 = `read_pico_*` + `epd_*`。")
lines.append("本仓已在 `pn_board_shim` 提供 `read_pico_*` 的 S31 实现，驱动侧为 CloudZao（`epd_*` 接口同名）。")
lines.append("因此**应用层可以直接迁移上游 main/**，需要做的是补齐接口差异，而不是重写应用。")
lines.append("")
lines.append("### 迁移步骤（下一步）")
lines.append("")
lines.append("1. 新建组件 `pn_main`，复制上游 `main/` 全部源文件")
lines.append("2. 暂时停用 `pn_app`（避免 `app_main` 重复定义）")
lines.append("3. 编译，收集 undefined symbol 列表")
lines.append("4. 逐个补齐：优先用 `pn_board_shim` 已有实现，缺的按 S31 重写")
lines.append("5. 编译通过 → 刷机验证 → 提交")

with open(DOC, "a", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")

print("read_pico:", len(rp), "epd_:", len(ep), "已写入", DOC)
