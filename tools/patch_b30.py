import io

R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if '8bpp 真帧生成' not in s:
    # 定位 base 函数里的 1bpp 主循环
    k = s.find('for (int y = crop_to.y; y < y_end; y++) {')
    if k < 0:
        raise SystemExit('main diff loop not found')
    # 花括号匹配找循环结尾
    depth = 0
    i = k
    while i < len(s):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                break
        i += 1
    loop = s[k:i + 1]

    new = ('/* 8bpp 真帧生成：to/from 是真正的旧/新帧 */\n'
           '    if (epd_get_diff_8bpp()) {\n'
           '        for (int y = crop_to.y; y < y_end; y++) {\n'
           '            dirty_lines[y] = interlace_4bpp_line_scalar(\n'
           '                to + (size_t)y * (size_t)(fb_width / 2),\n'
           '                from + (size_t)y * (size_t)(fb_width / 2),\n'
           '                interlaced + (size_t)y * (size_t)fb_width,\n'
           '                col_dirtyness, fb_width) != 0;\n'
           '        }\n'
           '    } else {\n        ' + loop + '\n    }')
    s = s[:k] + new + s[i + 1:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

# 移除 highlevel 里旧的 8bpp 生成块
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()
k2 = h.find('if (epd_get_diff_8bpp()) {')
if k2 > 0:
    start = h.rfind('{', 0, k2)
    depth = 0
    i = start
    while i < len(h):
        if h[i] == '{':
            depth += 1
        elif h[i] == '}':
            depth -= 1
            if depth == 0:
                break
        i += 1
    h = h[:start] + h[i + 1:]
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

# 打开开关
B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('render:', '8bpp 真帧生成' in io.open(R, encoding='utf-8').read(),
      'hl_removed:', 's8_stride' not in io.open(H, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
