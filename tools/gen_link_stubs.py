"""gen_link_stubs.py — 解析链接缺失符号并生成空实现，先让链接通过"""
import os
import re
import subprocess
import sys

ROOT = r"D:\deepseek\pn_port"
OUT = os.path.join(ROOT, "components", "pn_app", "pn_link_stubs.c")
IDF_PY = r"D:\esp\tools\python\v6.1.1\venv\Scripts\python.exe"
IDF = r"D:\esp\v6.1.1\esp-idf\tools\idf.py"

env = dict(os.environ)
env["IDF_TOOLS_PATH"] = r"D:\esp\tools"
env["IDF_PATH"] = r"D:\esp\v6.1.1\esp-idf"
env["IDF_PYTHON_ENV_PATH"] = r"D:\esp\tools\python\v6.1.1\venv"
env["ESP_IDF_VERSION"] = "6.1.1"
env["PYTHONUTF8"] = "1"
env["PATH"] = (r"D:\esp\tools\python\v6.1.1\venv\Scripts;"
               r"D:\esp\tools\riscv32-esp-elf\esp-15.2.0_20251204\riscv32-esp-elf\bin;"
               r"D:\esp\tools\cmake\4.0.3\bin;"
               r"D:\esp\tools\ninja\1.12.1;"
               r"D:\esp\tools\ccache\4.12.1;" + env.get("PATH", ""))

print("building…", flush=True)
res = subprocess.run([IDF_PY, IDF, "-C", ROOT, "build"],
                     capture_output=True, text=True, encoding="utf-8", errors="replace", env=env)
log = res.stdout + res.stderr

syms = sorted(set(re.findall(r"undefined reference to [`'\"]([A-Za-z_]\w*)", log)))
print("缺失符号数:", len(syms))
if not syms:
    sys.exit(0)

lines = ["/* 自动生成：链接缺失符号的空实现（待逐个替换为真实实现） */",
         "#include <stdbool.h>",
         "#include <stdint.h>",
         "",
         "/* 空参数表：允许任意调用约定，先保证链接通过 */"]
for s in syms:
    lines.append("void %s() {}" % s)
lines.append("")

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines))
print("wrote", OUT)
for s in syms[:20]:
    print("  ", s)
