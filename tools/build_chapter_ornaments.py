"""取出小幅章首花饰，按图选与阅读尺寸采样。 / Prepare printer's ornaments for the picker and the page."""
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "assets/chapter-press"
OUTPUT = ROOT / "components/pn_personalization/pn_chapter_ornaments.inc"
# 原稿中独立的小记号；宽度以 1024 单位栏宽计。 / Isolated marks on the source sheet and their design widths.
MARKS = (
    ("ridge", "ornaments.png", (16, 25, 878, 294), 392),
    ("tide", "ornaments.png", (15, 375, 884, 613), 492),
    ("corner_eave", "corner-eave.png", None, 244),
    ("drybrush", "art-openers.png", (58, 174, 892, 305), 805),
    ("engraving", "art-openers.png", (55, 584, 895, 823), 813),
    ("disc", "art-openers.png", (117, 1041, 327, 1263), 211),
)

# 原稿纸白处的排版文字单独清除，书页会按真实字体绘制。/ Knock out specimen lettering; the reader supplies its own live type.
TEXT_KNOCKOUT = {
    "drybrush": (151, 174, 554, 231),
    "engraving": (55, 584, 557, 711),
    "disc": (151, 1110, 327, 1202),
}


def main():
    sheets = {name: Image.open(ART / name).convert("L") for name in {m[1] for m in MARKS}}
    lines = ["/* 原创花饰，仅含墨量。/ Original ornaments, stored as ink coverage. */"]
    for name, source, bounds, units in MARKS:
        tile = ImageOps.invert(sheets[source].crop(bounds))
        if name in TEXT_KNOCKOUT:
            l,t,r,b = TEXT_KNOCKOUT[name]
            ImageDraw.Draw(tile).rectangle((l-bounds[0], t-bounds[1], r-bounds[0], b-bounds[1]), fill=0)
            tile = tile.point(lambda v: 0 if v < 20 else min(255, round((v-20)*255/211)))
        else:
            tile = tile.point(lambda v: 0 if v < 36 else min(255, (v-36)*255//190))
        tile = tile.crop(tile.getbbox())
        for measure in (268, 620):
            width = round(units*measure/1024)
            height_scale = 1.04 if name == "corner_eave" else 1.0
            height = max(1, round(width*tile.height/tile.width*height_scale))
            # 分别控制细刻线、飞白纹理和实色弧边的缩印墨量。/ Preserve engraving lines, dry-brush grain and solid arc edges at their print sizes.
            if name == "engraving":
                stroke = 3
            elif name in ("corner_eave", "disc"):
                stroke = 1
            elif source == "art-openers.png":
                stroke = 3 if measure == 268 else 1
            else:
                stroke = 5 if measure == 268 else 3
            ink = tile.filter(ImageFilter.MaxFilter(stroke)) if stroke > 1 else tile
            if name == "engraving":
                # 缩略图略加重，阅读尺寸保留细线之间的纸白。/ Slightly reinforce thumbnails and keep open channels between full-page lines.
                ink = Image.blend(tile, ink, 0.45 if measure == 268 else 0.22)
            art = ink.resize((width, height), Image.Resampling.LANCZOS)
            if name == "corner_eave":
                # 在最终尺寸上淡化连片重墨，细轮廓保留较深灰阶。/ Lift solid ink at print size while keeping fine outlines darker.
                interior = art.filter(ImageFilter.MinFilter(3))
                art = ImageChops.subtract(art, interior.point(lambda v: round(v * 0.29)))
                art = art.point(lambda v: round(v * 0.86))
            values = []
            for y in range(height):
                for x in range(0, width, 2):
                    lo = (art.getpixel((x,y))+8)//17
                    hi = (art.getpixel((x+1,y))+8)//17 if x+1 < width else 0
                    values.append(lo | hi<<4)
            ident = f"{name}_{measure}"
            lines.append(f"static const uint8_t {ident}_data[]={{")
            for offset in range(0,len(values),24):
                lines.append("    "+",".join(f"0x{n:02x}" for n in values[offset:offset+24])+",")
            lines.extend(["};",f"static const ornament_t {ident}={{{width},{height},{ident}_data}};"])
    OUTPUT.write_text("\n".join(lines)+"\n", encoding="utf8", newline="\n")


if __name__ == "__main__":
    main()
