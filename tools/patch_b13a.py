import io

# 1) render.c：新增开关（默认关闭，行为不变）
R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if 's_diff_8bpp' not in s:
    anchor = 'EpdRect epd_difference_image_cropped('
    i = s.find(anchor)
    if i < 0:
        raise SystemExit('render anchor missing')
    add = ('/* 差分格式开关：0=1bpp 掩码（默认，保持现状）；1=8bpp 交错（白推所需） */\n'
           'static bool s_diff_8bpp = false;\n'
           'void epd_set_diff_8bpp(bool enable) { s_diff_8bpp = enable; }\n'
           'bool epd_get_diff_8bpp(void) { return s_diff_8bpp; }\n\n')
    s = s[:i] + add + s[i:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

# 2) epdiy.h：导出声明
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\epdiy.h'
h = io.open(H, encoding='utf-8', errors='replace').read()
if 'epd_set_diff_8bpp' not in h:
    j = h.rfind('\n')
    h = h.rstrip() + '\n\n/* 差分格式开关（白推 4bpp 交错路径） */\nvoid epd_set_diff_8bpp(bool enable);\nbool epd_get_diff_8bpp(void);\n'
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

print('switch added:', 'epd_set_diff_8bpp' in io.open(R, encoding='utf-8').read(),
      'epd_set_diff_8bpp' in io.open(H, encoding='utf-8').read())
