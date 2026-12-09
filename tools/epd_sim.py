"""
EPD 离线仿真器（M1）

把「差分 → 交错 → LUT 查表 → 2bpp 扫描字节」这条链路在 PC 上跑通，
输出 PNG 用于肉眼校验相位方案，避免反复刷机。

用法:
    python tools/epd_sim.py out.png

说明:
- 屏幕逻辑尺寸 684x1216（4bpp，stride=342）
- 差分缓冲：1 字节/像素，格式 (to<<4)|from
- 转换表：1024 字节，索引 (to<<4)|from，值 0..3（2bpp 目标码）
- 输出：每 4 像素打 1 字节（2bpp）
"""
import sys
from PIL import Image, ImageDraw

W, H = 684, 1216


def make_frame_a():
    """帧 A：白底 + 黑字块模拟。"""
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    for row in range(8):
        y = 100 + row * 120
        d.rectangle([40, y, 40 + 500, y + 60], fill=0)
        d.rectangle([40, y + 70, 40 + 200, y + 90], fill=40)
    return img


def make_frame_b():
    """帧 B：白底 + 不同位置内容（模拟翻页）。"""
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    for row in range(8):
        y = 160 + row * 120
        d.rectangle([60, y, 60 + 460, y + 60], fill=0)
    return img


def to_4bpp(img):
    """灰度 → 4bpp 字节流（每字节 2 像素，高 nibble 为左像素）。"""
    px = img.load()
    out = bytearray(W * H // 2)
    i = 0
    for y in range(H):
        for x in range(0, W, 2):
            hi = px[x, y] * 15 // 255
            lo = px[x + 1, y] * 15 // 255
            out[i] = (hi << 4) | lo
            i += 1
    return bytes(out)


def interlace(to4, from4):
    """4bpp 两帧 → 1 字节/像素 (to<<4)|from。"""
    out = bytearray(W * H)
    for p in range(W * H):
        b = p >> 1
        t = (to4[b] >> 4) if (p & 1) == 0 else (to4[b] & 0x0F)
        f = (from4[b] >> 4) if (p & 1) == 0 else (from4[b] & 0x0F)
        out[p] = (t << 4) | f
    return bytes(out)


def build_lut():
    """生成 1024 字节转换表：目标越黑 → 码值越小（0=黑, 3=白）。"""
    lut = bytearray(1024)
    for to in range(16):
        for frm in range(16):
            lut[(to << 4) | frm] = min(3, max(0, to * 3 // 15))
    return bytes(lut)


def lookup_2bpp(inter, lut):
    """逐像素查表，4 像素打包 1 字节（低 2 位为第 1 像素）。"""
    out = bytearray(W * H // 4)
    j = 0
    for p in range(0, W * H, 4):
        v = 0
        for k in range(4):
            v |= (lut[inter[p + k]] & 3) << (2 * k)
        out[j] = v
        j += 1
    return bytes(out)


def decode_2bpp(buf):
    """2bpp → 灰度图，用于目视检查。"""
    img = Image.new("L", (W, H), 255)
    px = img.load()
    for p in range(W * H):
        byte = buf[p >> 2]
        val = (byte >> (2 * (p & 3))) & 3
        px[p % W, p // W] = [0, 85, 170, 255][val]
    return img


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else "sim_out.png"

    a = to_4bpp(make_frame_a())
    b = to_4bpp(make_frame_b())
    lut = build_lut()

    inter = interlace(a, b)
    scan = lookup_2bpp(inter, lut)
    img = decode_2bpp(scan)
    img.save(out_path)

    print(f"frame A/B 已生成 4bpp: {len(a)} 字节")
    print(f"交错缓冲: {len(inter)} 字节（1 字节/像素）")
    print(f"2bpp 扫描: {len(scan)} 字节（4 像素/字节）")
    print(f"输出: {out_path}")


if __name__ == "__main__":
    main()
