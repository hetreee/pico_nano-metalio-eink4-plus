import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'ASYNCFB' not in s:
    k = s.find('epd_difference_image_cropped(frame, a->st->back_fb, full, a->diff,')
    if k < 0:
        raise SystemExit('async diff call not found')
    e = s.find(';', k) + 1
    # 跳到该语句行尾
    e = s.find('\n', e) + 1
    probe = ('    { const size_t an = (size_t)epd_width() * (size_t)epd_height();\n'
             '      size_t anw = 0;\n'
             '      if (a->diff) for (size_t q = 0; q < an; q++)\n'
             '          if (a->diff[q] != 0xFF) anw++;\n'
             '      ESP_LOGW("ASYNCFB", "nonwhite=%u/%u", (unsigned)anw, (unsigned)an); }\n')
    s = s[:e] + probe + s[e:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ASYNCFB' in io.open(P, encoding='utf-8').read())
