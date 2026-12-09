"""
生成 1.2.7 对照清单：逐组件/逐目录比对上游与本仓，输出 docs/CHECKLIST_127.md

用法: python tools/gen_checklist.py [上游目录]
"""
import hashlib
import os
import sys

UP = sys.argv[1] if len(sys.argv) > 1 else r"D:\deepseek\pn127"
LOCAL = r"D:\deepseek\pn_port"
OUT = os.path.join(LOCAL, "docs", "CHECKLIST_127.md")

# 这些组件按设计由我们的 S31 适配替代（不追求与上游逐字节一致）
S31_OWN = {
    "epdiy": "CloudZao RISC-V 驱动（上游为 Xtensa 汇编，无法用于 S31）",
    "read_pico": "我们的板级 shim（pico_board_shim）提供 read_pico_* 接口",
    "read_pico_pmu": "我们的 PMU 适配（TPS65185）",
    "cst836u": "我们的触摸适配（FT6336U → cst836u_read）",
    "sy7636a": "上游 PMIC 驱动（本机为 TPS65185，暂不需要）",
    "fca9555": "上游 IO 扩展器（本机为 PCA9555，已在 shim 内实现）",
    "sc7a20h": "上游加速度计（本机未使用）",
    "pwm_audio": "上游音频（本机未使用）",
}


def file_hash(path):
    try:
        with open(path, "rb") as f:
            return hashlib.md5(f.read()).hexdigest()
    except OSError:
        return None


def tree(root):
    out = {}
    if not os.path.isdir(root):
        return out
    for cur, dirs, files in os.walk(root):
        dirs[:] = [d for d in dirs if d not in (".git", "build", "managed_components")]
        for f in files:
            p = os.path.join(cur, f)
            rel = os.path.relpath(p, root)
            out[rel] = (os.path.getsize(p), file_hash(p))
    return out


def main():
    rows = []
    comp_root_up = os.path.join(UP, "components")
    comps = sorted(d for d in os.listdir(comp_root_up) if os.path.isdir(os.path.join(comp_root_up, d)))

    for comp in comps:
        up_tree = tree(os.path.join(comp_root_up, comp))
        lo_tree = tree(os.path.join(LOCAL, "components", comp))
        if not lo_tree:
            status = "缺失"
        else:
            same = sum(1 for k, v in up_tree.items() if lo_tree.get(k) == v)
            total = max(len(up_tree), 1)
            if same == total and len(lo_tree) == len(up_tree):
                status = "一致"
            elif same == 0:
                status = "完全不同"
            else:
                status = f"部分一致 {same}/{total}"
        note = S31_OWN.get(comp, "")
        rows.append((comp, len(up_tree), len(lo_tree), status, note))

    lines = ["# pico_nano 1.2.7 全量对照清单", ""]
    lines.append("上游：`D:\\deepseek\\pn127`（v1.2.7, abd22db）")
    lines.append("本仓：`D:\\deepseek\\pn_port`（分支 sync-127）")
    lines.append("")
    lines.append("## 一、组件对照")
    lines.append("")
    lines.append("| 组件 | 上游文件数 | 本仓文件数 | 一致度 | 说明 |")
    lines.append("|---|---|---|---|---|")
    for c, u, l, st, note in rows:
        lines.append(f"| `{c}` | {u} | {l} | {st} | {note} |")

    # main 对照
    up_main = tree(os.path.join(UP, "main"))
    lo_app = tree(os.path.join(LOCAL, "components", "pn_app"))
    lines += ["", "## 二、main/ 与 pn_app/ 对照", ""]
    lines.append(f"- 上游 `main/` 文件数：{len(up_main)}")
    lines.append(f"- 本仓 `pn_app/` 文件数：{len(lo_app)}")
    lines.append("")
    lines.append("上游 main 文件清单（需逐项确认功能是否已在本仓实现）：")
    lines.append("")
    for f in sorted(up_main):
        lines.append(f"- `{f}`")

    # 其他顶层资源
    lines += ["", "## 三、顶层资源与构建", ""]
    for name in ("partitions.csv", "sdkconfig.defaults", "CMakeLists.txt"):
        p_up = os.path.join(UP, name)
        p_lo = os.path.join(LOCAL, name)
        st = "一致" if (os.path.exists(p_up) and os.path.exists(p_lo)
                       and file_hash(p_up) == file_hash(p_lo)) else "不同/缺失"
        lines.append(f"- `{name}`：{st}")
    for d in ("assets", "tools", "docs"):
        n_up = len(tree(os.path.join(UP, d)))
        n_lo = len(tree(os.path.join(LOCAL, d)))
        lines.append(f"- `{d}/`：上游 {n_up} 文件 / 本仓 {n_lo} 文件")

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

    print(f"组件 {len(rows)} 个，main {len(up_main)} 文件 → {OUT}")
    for c, u, l, st, _ in rows:
        print(f"  {c:22s} {st}")


if __name__ == "__main__":
    main()
