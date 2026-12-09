import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('const void *saved=hardware.hl.waveform;hardware.hl.waveform=&E0470_WAVEFORM;'
       '\n        result=epd_hl_update_screen_full(&hardware.hl,MODE_GC16,25);hardware.hl.waveform=saved;')
new = ('const void *saved=hardware.hl.waveform;hardware.hl.waveform=&E0470_FULL_WAVEFORM;'
       ' /* EXIT-WF: GC16 必须配 48 相完整波形 */'
       '\n        result=epd_hl_update_screen_full(&hardware.hl,MODE_GC16,25);hardware.hl.waveform=saved;')

if 'EXIT-WF' not in s:
    if old not in s:
        raise SystemExit('exit block not found')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'EXIT-WF' in io.open(P, encoding='utf-8').read())
