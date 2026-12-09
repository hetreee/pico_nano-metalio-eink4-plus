import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = 'if(full_gc16)hardware.hl.waveform=&E0470_FULL_WAVEFORM;'
new = 'if(full_gc16){epd_clear();hardware.hl.waveform=&E0470_FULL_WAVEFORM;} /* 全刷先推白 */'

if '全刷先推白' not in s:
    if old not in s:
        raise SystemExit('anchor missing')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', '全刷先推白' in io.open(P, encoding='utf-8').read())
