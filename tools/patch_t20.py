import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'CLRDBG' not in s:
    n = s.count('if(full){epd_clear();')
    s = s.replace('if(full){epd_clear();',
                  'ESP_LOGW("CLRDBG","full=%d reason=%s",(int)full,reason?reason:"?"); if(full){epd_clear();')
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('patched sites:', n)
else:
    print('already')

print('ok:', 'CLRDBG' in io.open(P, encoding='utf-8').read())
