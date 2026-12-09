import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'ECHSEL' not in s:
    i = s.find('ESP_LOGI(TAG,"Present mode=')
    if i < 0:
        raise SystemExit('present-mode log not found')
    j = s.find(');', i) + 2
    add = ('\n        { extern unsigned g_lutsel_mode, g_lutsel_size; extern int g_lutsel_eight;'
           ' extern int g_bufpar_w;\n'
           '          ESP_LOGI("ECHSEL", "mode=0x%X size=%u eight=%d bpw=%d",\n'
           '                   g_lutsel_mode, g_lutsel_size, g_lutsel_eight, g_bufpar_w); }')
    s = s[:j] + add + s[j:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ECHSEL' in io.open(P, encoding='utf-8').read())
