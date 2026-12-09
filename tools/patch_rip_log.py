import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
       '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode)return false;')

new = ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
       '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode){'
       'ESP_LOGW("RIPDBG","rej armed=%d b=%d l=%d mode=0x%X amode=0x%X",'
       '(int)active.armed,build&&*build?1:0,lookup&&*lookup?1:0,'
       '(unsigned)mode,(unsigned)active.mode);return false;}'
       'ESP_LOGI("RIPDBG","sel mode=0x%X push=%d ghost_all=%d",'
       '(unsigned)mode,(int)active.white_push,0);')

if 'RIPDBG' not in s:
    if old not in s:
        raise SystemExit('anchor not found')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('ok')
