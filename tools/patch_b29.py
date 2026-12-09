import io
import re

L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()

if 'EXTREME' not in s:
    m = re.search(r'        epd_input\[j\] = \(uint8_t\)\(\(conversion_lut\[.*?\) << 6\)\);\n', s, re.S)
    if not m:
        raise SystemExit('lookup body not found')
    new = ('        /* EXTREME: 只输出纯黑/纯白，用于判断映射问题还是链路问题 */\n'
           '        epd_input[j] = (uint8_t)((conversion_lut[p[0]] & 3u) ? 0x00 : 0xFF);\n')
    s = s[:m.start()] + new + s[m.end():]
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('ok:', 'EXTREME' in io.open(L, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
