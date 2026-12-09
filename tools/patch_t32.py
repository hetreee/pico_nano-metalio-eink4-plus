import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'HLFB' not in s:
    k = s.find('ESP_LOGW("HLWAVE"')
    if k < 0:
        raise SystemExit('HLWAVE anchor missing')
    line_start = s.rfind('\n', 0, k) + 1
    probe = ('    { const size_t fb_n = (size_t)(epd_width() / 2) * (size_t)epd_height();\n'
             '      size_t nw = 0;\n'
             '      if (state->back_fb) for (size_t k3 = 0; k3 < fb_n; k3++)\n'
             '          if (state->back_fb[k3] != 0xFF) nw++;\n'
             '      ESP_LOGW("HLFB", "nonwhite=%u/%u", (unsigned)nw, (unsigned)fb_n); }\n')
    s = s[:line_start] + probe + s[line_start:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'HLFB' in io.open(P, encoding='utf-8').read())
