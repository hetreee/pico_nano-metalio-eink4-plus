"""gen_wave.py — 从交接包 code/ 里的波形头，生成可直接编进工程的 C 数据表

用法：python gen_wave.py
输入：D:/deepseek/handoff_v4/code/{wave15,wave38,wave44,wave57,gc16,gl16,du}_edc.h
输出：port/wave/edc_wave_data.inc 与 port/wave/edc_wave_meta.inc
校验：同时在 Python 侧算 CRC32，打印与文档值对照。
"""
from __future__ import annotations

import os
import re
import zlib

HANDOFF = r"D:\deepseek\handoff_v4\code"
OUT = os.path.dirname(os.path.abspath(__file__))

TABLES = [
    # (C 名, 源文件, 相数, 文档 CRC, 是否可用, 说明)
    ("edc_wave38", "wave38", "wave38_edc.h", 38, 0xA897F90B, 1, "档位38相 正文默认"),
    ("edc_wave44", "wave44", "wave44_edc.h", 44, 0x7659CE49, 1, "档位44相 均衡"),
    ("edc_wave57", "wave57", "wave57_edc.h", 57, 0xA7FEEAD0, 1, "档位57相 慢速/高对比"),
    ("edc_wave15", "wave15", "wave15_edc.h", 15, 0xE32E3C35, 1, "档位15相 二值极速"),
    ("edc_wave_du", "du", "du_edc.h", 20, 0xBF55DAE2, 1, "DU 20相 二值"),
    ("edc_wave_gc16", "gc16", "gc16_edc.h", 48, 0x67EE5668, 1, "GC16 48相 全刷"),
    ("edc_wave_gl16", "gl16", "gl16_edc.h", 37, 0x821F36D7, 0, "GL16 37相 参照(对角DC失衡,勿用)"),
]

HEX = re.compile(r"0x([0-9A-Fa-f]{1,2})\b")


def strip_comments(t: str) -> str:
    t = re.sub(r"/\*.*?\*/", "", t, flags=re.S)
    return re.sub(r"//[^\n]*", "", t)


def read_table(path: str, phases: int) -> bytes:
    raw = strip_comments(open(path, encoding="utf-8", errors="replace").read())
    m = re.search(r"=\s*\{", raw)
    body = raw[m.end():] if m else raw
    vals = [int(h, 16) for h in HEX.findall(body)][: phases * 64]
    if len(vals) != phases * 64:
        raise SystemExit(f"{path}: 期望 {phases*64} 字节，实得 {len(vals)}")
    return bytes(vals)


def fmt_array(name: str, data: bytes, phases: int) -> str:
    lines = [f"static const uint8_t {name}_data[{phases}][16][4] = {{"]
    for ph in range(phases):
        rows = []
        for to in range(16):
            b = data[ph * 64 + to * 4: ph * 64 + to * 4 + 4]
            rows.append("{" + ",".join(f"0x{x:02X}" for x in b) + "}")
        lines.append("    {" + ",".join(rows) + "},")
    lines.append("};")
    return "\n".join(lines)


def main():
    out_data, out_meta = [], []
    out_data.append("/* 自动生成：请勿手改。源：handoff_v4/code 下的 waveNN_edc.h（gen_wave.py） */\n")
    out_meta.append("/* 自动生成：波形注册表 */\n")
    entries = []
    print(f"{'C 名':16s} {'相':>3s} {'字节':>6s} {'算得 CRC':>10s} {'文档 CRC':>10s} 一致")
    for cname, alias, fname, phases, doc_crc, usable, note in TABLES:
        data = read_table(os.path.join(HANDOFF, fname), phases)
        crc = zlib.crc32(data) & 0xFFFFFFFF
        ok = crc == doc_crc
        print(f"{cname:16s} {phases:3d} {len(data):6d} 0x{crc:08X} 0x{doc_crc:08X} {ok}")
        if not ok:
            raise SystemExit(f"{cname} CRC 不匹配！")
        out_data.append(fmt_array(cname, data, phases))
        out_data.append("")
        entries.append((cname, alias, phases, crc, usable, note))

    for cname, alias, phases, crc, usable, note in entries:
        out_meta.append(f'{{ "{alias}", {phases}, {cname}_data, 0x{crc:08X}u, {usable}u, "{note}" }},')

    open(os.path.join(OUT, "edc_wave_data.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(out_data))
    open(os.path.join(OUT, "edc_wave_meta.inc"), "w", encoding="utf-8", newline="\n").write("\n".join(out_meta))
    print(f"\n写出 edc_wave_data.inc / edc_wave_meta.inc 到 {OUT}")
    print(f"表数 {len(entries)}，总字节 {sum(p*64 for _,_,p,_,_,_ in entries)}")


if __name__ == "__main__":
    main()
