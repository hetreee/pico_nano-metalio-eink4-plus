"""
LUT 离线对比工具（T8）

用途：在 PC 上比较「驱动原表」与「ripple 表」的字节内容，避免反复刷机。

用法：
    python tools/lut_diff.py <waveform.c>

功能：
    1. 从波形源文件里抽取 16x4 的相位 LUT 数据（形如 { 0x.., 0x.., ... } 的 64 字节/相）
    2. 按驱动 build_2ppB_lut_1k 的规则展开成 1024 字节转换表
    3. 输出指定相位的 1024 字节十六进制，可直接与设备端 dump 对比

注意：本工具只做只读解析，不修改任何文件。
"""
import re
import sys


def extract_phases(text):
    """从 C 源里提取所有 64 字节的相位表（16x4）。"""
    arrays = re.findall(r"\{([^{}]*)\}", text)
    phases = []
    groups = []
    for body in arrays:
        nums = re.findall(r"0x[0-9a-fA-F]+", body)
        if len(nums) == 4:
            groups.append([int(n, 16) for n in nums])
    for i in range(0, len(groups) - 15, 16):
        phases.append([b for g in groups[i:i+16] for b in g])
    return phases


def build_1k(phase64):
    """按 build_2ppB_lut_1k 规则：lut[(to<<4)|(from_packed*4)+k] = 2bit。"""
    lut = bytearray(1024)
    idx = 0
    for to in range(16):
        for from_packed in range(4):
            base = (to << 4) | (from_packed * 4)
            packed = phase64[idx]
            idx += 1
            lut[base + 0] = (packed >> 6) & 3
            lut[base + 1] = (packed >> 4) & 3
            lut[base + 2] = (packed >> 2) & 3
            lut[base + 3] = (packed >> 0) & 3
    return bytes(lut)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
    phases = extract_phases(text)
    print(f"找到 {len(phases)} 个相位表（64 字节/相）")
    if not phases:
        return 1
    for i in (0, len(phases) // 2, len(phases) - 1):
        table = build_1k(phases[i])
        head = " ".join(f"{b:02x}" for b in table[:16])
        print(f"phase[{i}] 前16字节: {head}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
