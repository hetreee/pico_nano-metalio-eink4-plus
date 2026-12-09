import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = '    else if(rippling){'
if 'ripple-banded' not in s:
    k = s.find(anchor)
    if k < 0:
        raise SystemExit('rippling branch not found')
    branch = ('    else if(ripple_turn && body_refresh && known && !deep_clean){\n'
              '        /* ripple-banded: 应用层 8 条带波纹 */\n'
              '        const int bands = 8;\n'
              '        const int bh = epd_height() / bands;\n'
              '        for (int b = 0; b < bands; b++) {\n'
              '            EpdRect band = {0, b * bh, epd_width(), bh};\n'
              '            (void)epd_hl_update_area(&hardware.hl, MODE_GL16, 25, band);\n'
              '        }\n'
              '        result = EPD_DRAW_SUCCESS;\n'
              '        mode = MODE_GL16;\n'
              '        management_full = false;\n'
              '        reason = "ripple-banded";\n'
              '    }\n')
    s = s[:k] + branch + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ripple-banded' in io.open(P, encoding='utf-8').read())
