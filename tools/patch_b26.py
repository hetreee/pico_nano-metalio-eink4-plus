import io

L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()
if 'LUTSEL' not in s:
    a = 'LutFunctionPair find_lut_functions(enum EpdDrawMode mode, uint32_t lut_size) {'
    b = a + ('\n    { static unsigned n; if (n < 6u) { n++;\n'
            '      ESP_LOGW("LUTSEL", "n=%u mode=0x%X size=%u eight=%d", n, (unsigned)mode,\n'
            '               (unsigned)lut_size, (int)epd_get_diff_8bpp()); } }')
    s = s.replace(a, b, 1)
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

C = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\render_context.c'
c = io.open(C, encoding='utf-8', errors='replace').read()
if 'BUFPAR' not in c:
    old = '*bytes_per_line = epd_get_diff_8bpp() ? area.width'
    new = ('{ static unsigned n; if (n < 6u) { n++;\n'
           '      ESP_LOGW("BUFPAR", "n=%u w=%d eight=%d", n, (int)area.width, (int)epd_get_diff_8bpp()); } }\n    ' + old)
    if old in c:
        c = c.replace(old, new, 1)
        io.open(C, 'w', encoding='utf-8', newline='\n').write(c)

print('lut:', 'LUTSEL' in io.open(L, encoding='utf-8').read(),
      'ctx:', 'BUFPAR' in io.open(C, encoding='utf-8').read())
