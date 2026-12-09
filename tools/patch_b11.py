import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = 'xTaskCreate(ild_task, "ild", 3072, NULL, 1, NULL);'
new = ('{ BaseType_t ild_ok = xTaskCreate(ild_task, "ild", 3072, NULL, 1, NULL);\n'
       '      ESP_LOGW(TAG, "ild_task create=%d", (int)ild_ok); }')

if old in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('patched')
else:
    print('anchor missing')
