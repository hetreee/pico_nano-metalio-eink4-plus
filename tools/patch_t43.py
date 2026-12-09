import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'HLCMP' not in s:
    anchor = ('const void *saved=hardware.hl.waveform;hardware.hl.waveform=&E0470_FULL_WAVEFORM;'
              ' /* EXIT-WF: GC16 必须配 48 相完整波形 */')
    k = s.find(anchor)
    if k < 0:
        raise SystemExit('exit anchor missing')
    probe = ('{ const size_t fn=(size_t)(epd_width()/2)*(size_t)epd_height(); size_t df=0;\n'
             '      for (size_t q=0; q<fn; q++) if (hardware.hl.back_fb[q]!=hardware.hl.front_fb[q]) df++;\n'
             '      ESP_LOGW("HLCMP","diff=%u/%u",(unsigned)df,(unsigned)fn); }\n        ')
    s = s[:k] + probe + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'HLCMP' in io.open(P, encoding='utf-8').read())
