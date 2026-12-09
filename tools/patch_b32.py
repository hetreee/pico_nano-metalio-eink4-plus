import io

L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()

old = '        epd_input[j] = p[0];  /* PASSTHRU 测试：直接透传 (to<<4)|from */'
new = ('        /* 4 像素各取各自的高 2 bit（目标灰度） */\n'
       '        epd_input[j] = (uint8_t)((p[0] >> 6) |\n'
       '                                 ((p[1] >> 6) << 2) |\n'
       '                                 ((p[2] >> 6) << 4) |\n'
       '                                 ((p[3] >> 6) << 6));')

if old in s:
    s = s.replace(old, new, 1)
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('ok:', 'p[3] >> 6) << 6' in io.open(L, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
