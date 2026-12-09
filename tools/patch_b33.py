import io

L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()

old_start = '        /* 4 像素各取各自的高 2 bit（目标灰度） */'
i = s.find(old_start)
if i > 0:
    j = s.find(';', s.find('((p[3] >> 6) << 6)', i)) + 1
    new = ('        /* 4 像素各取 to 的高 2 位 */\n'
           '        epd_input[j] = (uint8_t)((((p[0] >> 4) & 3u)) |\n'
           '                                 ((((p[1] >> 4) & 3u)) << 2) |\n'
           '                                 ((((p[2] >> 4) & 3u)) << 4) |\n'
           '                                 ((((p[3] >> 4) & 3u)) << 6));')
    s = s[:i] + new + s[j:]
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('ok:', '(p[3] >> 4)' in io.open(L, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
