import io
import os
import re

API = r"D:\deepseek\pn_port\components\pn_board_shim\pn_board_api.c"
DUPS = ["read_pico_sd_format", "read_pico_sd_get_info", "read_pico_sd_present",
        "read_pico_sd_remount", "read_pico_sd_start_probe"]

lines = io.open(API, encoding="utf-8", errors="replace").read().split("\n")
drop = set()

for name in DUPS:
    pat = re.compile(r"^(?:esp_err_t|void|bool|int|uint\w+|const \w+|float)\s+\**"
                     + re.escape(name) + r"\s*\(")
    for i, ln in enumerate(lines):
        if i in drop or not pat.search(ln):
            continue
        # 找到函数体并做花括号匹配
        j = i
        depth = 0
        started = False
        while j < len(lines):
            depth += lines[j].count("{") - lines[j].count("}")
            if "{" in lines[j]:
                started = True
            if started and depth <= 0:
                break
            j += 1
        for k in range(i, min(j + 1, len(lines))):
            drop.add(k)
        # 顺带删除紧随其后的空行
        k = j + 1
        while k < len(lines) and lines[k].strip() == "":
            drop.add(k)
            k += 1
            break
        break

out = [ln for i, ln in enumerate(lines) if i not in drop]
io.open(API, "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("删除行数:", len(drop))
text = "\n".join(out)
print("残留重复:", [n for n in DUPS if re.search(r"(?m)^\w[\w \*]*" + n + r"\s*\(", text)])
