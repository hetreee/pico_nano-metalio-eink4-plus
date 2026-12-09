import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'EXITRES' not in s:
    old = ('else if(mode==MODE_GC16){result=epd_hl_update_screen_full(&hardware.hl,MODE_GC16,25);'
           'management_full=!body_refresh;}')
    new = ('else if(mode==MODE_GC16){result=epd_hl_update_screen_full(&hardware.hl,MODE_GC16,25);'
           'management_full=!body_refresh;'
           'if(reading_exit){EpdRect fr=epd_full_screen();'
           'ESP_LOGW("EXITRES","result=0x%X area=%d,%d %dx%d",'
           '(unsigned)result,(int)fr.x,(int)fr.y,(int)fr.width,(int)fr.height);}}')
    if old not in s:
        raise SystemExit('anchor missing')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'EXITRES' in io.open(P, encoding='utf-8').read())
