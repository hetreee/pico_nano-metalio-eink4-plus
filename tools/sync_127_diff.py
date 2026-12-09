"""
1.2.2 → 1.2.7 差异对比（同步前评估）

用法:
    python tools/sync_127_diff.py [上游目录] [输出md]

默认上游目录 D:\\deepseek\\pn127，输出 docs/SYNC_127_DIFF.md
只读，不修改任何源码。
"""
import os
import sys

LOCAL = r"D:\deepseek\pn_port\components"
UPSTREAM = sys.argv[1] if len(sys.argv) > 1 else r"D:\deepseek\pn127"
OUT = sys.argv[2] if len(sys.argv) > 2 else r"D:\deepseek\pn_port\docs\SYNC_127_DIFF.md"

# 我们的独占组件/必须保留的差异
OURS = {"pn_epd", "epdiy", "pn_board_shim", "e0470_epaper_waveform"}
SKIP_EXT = {".png", ".jpg", ".bin", ".o", ".a"}


def walk(root):
    out = {}
    upc = os.path.join(root, "components")
    if not os.path.isdir(upc):
        return out
    for c, _, fs in os.walk(upc):
        for f in fs:
            p = os.path.join(c, f)
            rel = os.path.relpath(p, upc)
            top = rel.split(os.sep)[0]
            if top in OURS:
                continue
            if os.path.splitext(f)[1].lower() in SKIP_EXT:
                continue
            try:
                st = os.stat(p)
            except OSError:
                continue
            out[rel] = st.st_size
    return out


def main():
    up = walk(UPSTREAM)
    if not up:
        print("上游组件目录为空：", UPSTREAM)
        return 1

    rows, added, changed = [], [], []
    for rel, size in sorted(up.items()):
        lp = os.path.join(LOCAL, rel)
        if not os.path.exists(lp):
            added.append(rel)
        elif os.path.getsize(lp) != size:
            changed.append(rel)

    lines = ["# 1.2.2 → 1.2.7 组件差异", ""]
    lines.append(f"- 上游文件数: {len(up)}")
    lines.append(f"- 本地缺失(新增): {len(added)}")
    lines.append(f"- 大小不同(改动): {len(changed)}")
    lines.append("")
    lines.append("## 新增文件（上游有、我们没有）")
    lines += [f"- {r}" for r in added[:200]] or ["- (无)"]
    lines.append("")
    lines.append("## 改动文件（按大小差异）")
    lines += [f"- {r}" for r in changed[:300]] or ["- (无)"]

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print(f"新增 {len(added)} / 改动 {len(changed)} → {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
