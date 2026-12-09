"""
EPD 参数调优（M3）

对比不同条带数的波纹中间态与白推效果，输出网格图供选择。

用法: python tools/epd_sim3.py out.png
"""
import sys
from PIL import Image, ImageDraw

W, H = 684, 1216


def pg(shift, rects):
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    for y, x0, x1 in rects:
        d.rectangle([x0, y + shift, x1, y + shift + 56], fill=0)
    return img


def old_page():
    return pg(0, [(100 + r * 120, 40, 540) for r in range(8)])


def new_page():
    return pg(40, [(160 + r * 120, 60, 500) for r in range(6)])


def to_nib(img):
    px = img.load()
    return bytearray((px[p % W, p // W] * 15) // 255 for p in range(W * H))


def render(st):
    img = Image.new("L", (W, H))
    px = img.load()
    for p in range(W * H):
        px[p % W, p // W] = st[p] * 17
    return img


def direct(o, n):
    st = bytearray(o)
    for p in range(W * H):
        if n[p] != o[p]:
            st[p] = n[p]
    return st


def white_push(o, n):
    return bytearray(n)


def ripple(o, n, bands, progress=0.5):
    st = bytearray(o)
    bh = H // bands
    for p in range(W * H):
        y = p // W
        if (y // bh) / bands <= progress:
            st[p] = n[p]
    return st


def compose(imps, titles, path):
    pad, top = 10, 24
    w = sum(i.width for i in imps) + pad * (len(imps) + 1)
    h = max(i.height for i in imps) + top + pad
    c = Image.new("L", (w, h), 50)
    d = ImageDraw.Draw(c)
    x = pad
    for im, t in zip(imps, titles):
        d.text((x, 5), t, fill=255)
        c.paste(im, (x, top))
        x += im.width + pad
    c.save(path)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "sim_tune.png"
    o, n = to_nib(old_page()), to_nib(new_page())
    imps, titles = [], []
    imps.append(render(direct(o, n))); titles.append("direct")
    imps.append(render(white_push(o, n))); titles.append("white-push")
    for b in (4, 8, 12):
        imps.append(render(ripple(o, n, b))); titles.append(f"ripple {b} bands")
    compose(imps, titles, out)
    print("输出:", out)


if __name__ == "__main__":
    main()
