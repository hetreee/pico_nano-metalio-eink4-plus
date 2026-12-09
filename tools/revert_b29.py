import io

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(true);', 'epd_set_diff_8bpp(false);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

# 恢复正常 lookup（去掉 EXTREME）
L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()
old = ('        /* EXTREME: 只输出纯黑/纯白，用于判断映射问题还是链路问题 */\n'
       '        epd_input[j] = (uint8_t)((conversion_lut[p[0]] & 3u) ? 0x00 : 0xFF);\n')
new = ('        epd_input[j] = (uint8_t)((conversion_lut[p[0]] & 3u) |\n'
       '                                 ((conversion_lut[p[1]] & 3u) << 2) |\n'
       '                                 ((conversion_lut[p[2]] & 3u) << 4) |\n'
       '                                 ((conversion_lut[p[3]] & 3u) << 6));\n')
if old in s:
    s = s.replace(old, new, 1)
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

print('off:', 'epd_set_diff_8bpp(false)' in io.open(B, encoding='utf-8').read(),
      'restored:', 'EXTREME' not in io.open(L, encoding='utf-8').read())
