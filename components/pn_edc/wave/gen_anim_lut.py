"""gen_anim_lut.py — 生成动画专用 LUT（单向推进，15 相）

epdiy 格式：data[phase][to][from/4]，每对 2 bit，MSB = from0
  0 = hold, 1 = darken(黑), 2 = erase(白)
规则（每相）：
  to > from（目标更白） → erase
  to < from（目标更黑） → darken
  to == from            → hold
所有相相同 → 每次推进一级，重复 N 次收敛，direction 恒定（不会黑白交替）
"""
import os
import zlib

PHASES = 15
OUT = r"D:\deepseek\port\wave\edc_anim_lut.inc"

HOLD, DARKEN, ERASE = 0, 1, 2


def code_for(to: int, frm: int) -> int:
    if to == frm:
        return HOLD
    return ERASE if to > frm else DARKEN


def build() -> bytes:
    buf = bytearray()
    for _ph in range(PHASES):
        for to in range(16):
            for grp in range(4):          # from group: 4 pixels per byte
                byte = 0
                for k in range(4):
                    frm = grp * 4 + k
                    c = code_for(to, frm) & 0x03
                    shift = (3 - k) * 2       # MSB = from0
                    byte |= c << shift
                buf.append(byte)
    return bytes(buf)


data = build()
crc = zlib.crc32(data) & 0xFFFFFFFF
print(f"anim LUT: {len(data)} B, {PHASES} phases, crc=0x{crc:08X}")

lines = ["/* 自动生成：动画专用 LUT（单向推进，%d 相） */" % PHASES,
         "static const uint8_t edc_anim_data[%d][16][4] = {" % PHASES]
for ph in range(PHASES):
    rows = []
    for to in range(16):
        b = data[ph * 64 + to * 4: ph * 64 + to * 4 + 4]
        rows.append("{" + ",".join(f"0x{x:02X}" for x in b) + "}")
    lines.append("    {" + ",".join(rows) + "},")
lines.append("};")
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("wrote", OUT)

# 打印前两相，人工核对方向
for ph in (0, 1):
    print(f"phase {ph}:")
    for to in (0, 15):
        row = data[ph * 64 + to * 4: ph * 64 + to * 4 + 4]
        print(f"  to={to:2d}: " + " ".join(f"{b:02b}" for b in row))
