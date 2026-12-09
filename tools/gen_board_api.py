"""gen_board_api.py — 从上游头文件自动生成 read_pico_* 实现桩

策略：解析 read_pico_*.h 里的函数声明，生成签名一致的实现，
返回安全的默认值（ESP_OK / false / 0 / NULL），便于编译收敛。
"""
import os
import re

INC = r"D:\deepseek\pn_port\components\pn_board_shim\include"
OUT = r"D:\deepseek\pn_port\components\pn_board_shim\pn_board_api.c"

HEADERS = ["read_pico_pmu.h", "read_pico.h", "read_pico_board.h", "read_pico_init.h",
           "read_pico_epd_timing.h", "read_pico_sd.h"]

# 已在别处实现/需要真实实现的函数，跳过
SKIP = {
    "read_pico_init",
    "read_pico_deinit",
    "read_pico_epd_scan",
    "read_pico_epd_refresh_ms",
    "read_pico_epd_set_pclk",
    "read_pico_epd_pclk_mhz",
    "read_pico_epd_frame_target_us",
    "read_pico_epd_set_frame_target_us",
    "read_pico_epd_ckv_high_max_01us",
    "read_pico_epd_set_ckv_high_max_01us",
    "read_pico_epd_use_scan",
    "read_pico_epd_init_lcd",
"read_pico_i2c_bus", "read_pico_sy7636a", "read_pico_fca9555"}

decl_re = re.compile(
    r"^\s*(?P<ret>(?:const\s+)?[A-Za-z_][\w\s\*]*?)\s+"
    r"(?P<name>read_pico_\w+)\s*\((?P<args>[^;]*)\)\s*;",
    re.M)

funcs = {}
for h in HEADERS:
    path = os.path.join(INC, h)
    if not os.path.exists(path):
        continue
    text = open(path, encoding="utf-8", errors="replace").read()
    # 去掉注释，避免误匹配
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    for m in decl_re.finditer(text):
        name = m.group("name")
        if name in SKIP or name in funcs or 'pmu' in name:
            continue
        funcs[name] = (m.group("ret").strip(), " ".join(m.group("args").split()))

def default_return(ret):
    r = ret.replace("const", "").strip()
    if r == "void":
        return None
    if r == "esp_err_t":
        return "ESP_OK"
    if r == "bool":
        return "false"
    if "*" in r:
        return "NULL"
    return "0"

lines = ['/* 自动生成：read_pico_* 板级原语桩（后续按需替换为真实实现） */',
         '#include <stdbool.h>',
         '#include <stddef.h>',
         '#include <stdint.h>',
         '',
         '#include "esp_err.h"',
         '',
         '#include "read_pico.h"',
         '']

for name, (ret, args) in sorted(funcs.items()):
    params = args if args.strip() else "void"
    # 记录参数名用于 (void) 抑制告警
    pnames = re.findall(r"(\w+)\s*(?:,|$)", args.replace("*", " "))
    body = []
    for p in pnames:
        if p and p not in ("void", "const"):
            body.append("    (void)%s;" % p)
    dflt = default_return(ret)
    if dflt is not None:
        body.append("    return %s;" % dflt)
    lines.append("%s %s(%s) {" % (ret, name, params))
    lines.extend(body if body else ["    /* 空实现 */"])
    lines.append("}")
    lines.append("")

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines))

print("generated %d functions -> %s" % (len(funcs), OUT))
