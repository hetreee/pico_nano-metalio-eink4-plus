"""
EPD 相位方案仿真（M2）

在 PC 上模拟「逐相驱动」，对比三种方案最终面板状态：
  1. 直接翻页：只驱动变化像素（未变化处保留旧内容 → 残影）
  2. 白推    ：整屏先推到白，再写新内容（无残影）
  3. 波纹    ：按横带错相推进（中间态可见波纹）

用法: python tools/epd_sim2.py out.png
"""
import sys
from PIL import Image, ImageDraw

W, H = 684, 1216
BANDS = 8          # 波纹条带数


def page(offset=0, dark_rects=None):
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    for y, x0, x1 in (dark_rects or []):
        d.rectangle([x0, y + offset, x1, y + offset + 56], fill=0)
    return img


def old_page():
    return page(0, [(100 + r * 120, 40, 540) for r in range(8)])


def new_page():
    return page(40, [(160 + r * 120, 60, 500) for r in range(6)])


def to_4bpp(img):
    px = img.load()
    out = bytearray(W * H // 2)
    i = 0
    for y in range(H):
        for x in range(0, W, 2):
            out[i] = ((px[x, y] * 15 // 255) << 4) | (px[x + 1, y] * 15 // 255)
            i += 1
    return bytes(out)


def nib(b, p):
    return (b[p >> 1] >> 4) if (p & 1) == 0 else (b[p >> 1] & 0x0F)


def render(state):
    img = Image.new("L", (W, H))
    px = img.load()
    for p in range(W * H):
        px[p % W, p // W] = state[p] * 17
    return img


def sim_direct(old, new):
    """只驱动变化像素：未变化处保持旧值。"""
    st = bytearray(nib(old, p) for p in range(W * H))
    for p in range(W * H):
        t, f = nib(new, p), nib(old, p)
        if t != f:
            st[p] = t
    return st


def sim_white_push(old, new):
    """两帧：先整屏推白，再写新内容。"""
    st = bytearray(nib(old, p) for p in range(W * H))
    st = bytearray(15 for _ in range(W * H))          # 阶段1：全白
    for p in range(W * H):
        t = nib(new, p)
        if t != 15:
            st[p] = t                                  # 阶段2：写内容
    return st


def sim_ripple_mid(old, new, progress=0.5):
    """波纹中间态：每条带按错相推进，超过进度则已更新。"""
    st = bytearray(nib(old, p) for p in range(W * H))
    band_h = H // BANDS
    for p in range(W * H):
        y = p // W
        band = y // band_h
        t = nib(new, p)
        started = (band / BANDS) <= progress
        if started:
            st[p] = t
        elif t == 15 and nib(old, p) != 15:
            st[p] = nib(old, p)                        # 尚未刷到 → 残留旧内容
    return st


def compose(images, titles, path):
    pad, top = 12, 28
    w = sum(i.width for i in images) + pad * (len(images) + 1)
    h = max(i.height for i in images) + top + pad
    canvas = Image.new("L", (w, h), 60)
    d = ImageDraw.Draw(canvas)
    x = pad
    for img, title in zip(images, titles):
        d.text((x, 6), title, fill=255)
        canvas.paste(img, (x, top))
        x += img.width + pad
    canvas.save(path)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "sim_phase.png"
    old, new = to_4bpp(old_page()), to_4bpp(new_page())

    dir_img = render(sim_direct(old, new))
    wp_img = render(sim_white_push(old, new))
    rp_img = render(sim_ripple_mid(old, new, 0.5))

    compose([dir_img, wp_img, rp_img],
            ["direct (ghost)", "white push (clean)", "ripple mid-frame"],
            out)
    print("输出:", out)


if __name__ == "__main__":
    main()
