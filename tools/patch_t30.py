import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'HLCALL' not in s:
    k = s.find('epd_draw_base(')
    if k < 0:
        raise SystemExit('draw_base call not found')
    line_start = s.rfind('\n', 0, k) + 1
    probe = ('    ESP_LOGW("HLCALL", "mode=0x%X skip=%d dirty=%d", (unsigned)mode,\n'
             '             (mode & MODE_SKIP_UNCHANGED) ? 1 : 0, (int)((mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16));\n')
    s = s[:line_start] + probe + s[line_start:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'HLCALL' in io.open(P, encoding='utf-8').read())
