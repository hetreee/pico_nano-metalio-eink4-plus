import io

# 1) render_context.c: 打印 _ppB 与 bytes_per_line
C = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\render_context.c'
c = io.open(C, encoding='utf-8', errors='replace').read()
if 'RBPPAR' not in c:
    old = '*bytes_per_line = epd_get_diff_8bpp() ? area.width'
    if old in c:
        c = c.replace(old,
                      '{ static unsigned rn; if (rn < 4u) { rn++; '
                      'ESP_LOGW("RBPPAR", "n=%u ppb=%d bpw=%d w=%d eight=%d", rn, (int)_ppB, '
                      '(int)(epd_get_diff_8bpp() ? area.width : (area.width / 8 + (area.width % 8 > 0))), '
                      '(int)area.width, (int)epd_get_diff_8bpp()); } }\n    ' + old, 1)
        io.open(C, 'w', encoding='utf-8', newline='\n').write(c)

# 2) render_lcd.c: 打印渲染线程实际用的 bytes_per_line
R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_lcd\render_lcd.c'
r = io.open(R, encoding='utf-8', errors='replace').read()
if 'RLCDPAR' not in r:
    old2 = 'get_buffer_params(ctx, &bytes_per_line, &ptr_start, &min_y, &max_y, &_ppB);'
    if old2 in r:
        r = r.replace(old2, old2 +
                      '\n    { static unsigned rn; if (rn < 4u) { rn++; '
                      'ESP_LOGW("RLCDPAR", "n=%u bpw=%d ppb=%d min_y=%d max_y=%d", rn, '
                      'bytes_per_line, _ppB, min_y, max_y); } }', 1)
        if 'esp_log.h' not in r:
            r = '#include "esp_log.h"\n' + r
        io.open(R, 'w', encoding='utf-8', newline='\n').write(r)

print('ctx:', 'RBPPAR' in io.open(C, encoding='utf-8').read(),
      'lcd:', 'RLCDPAR' in io.open(R, encoding='utf-8').read())
