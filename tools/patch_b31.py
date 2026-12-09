import io
import re

L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()

m = re.search(r'        epd_input\[j\] = \(uint8_t\)\(\(conversion_lut\[p\[0\]\].*?\);', s, re.S)
if m and 'PASSTHRU' not in s:
    s = s[:m.start()] + '        epd_input[j] = p[0];  /* PASSTHRU 测试：直接透传 (to<<4)|from */' + s[m.end():]
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('ok:', 'PASSTHRU' in io.open(L, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
