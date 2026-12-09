import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'for(;;){uint64_t now=now_ms();'
block = anchor + '\n' + (
    '        { static uint64_t ild_at; if(now-ild_at>=30000u){ ild_at=now;\n'
    '          extern uint32_t g_ild_dirty; extern uint8_t g_ild_out[6]; extern unsigned g_ild_hits;\n'
    '          ESP_LOGI(TAG,"ILDBG hits=%u dirty=%u out=%02x%02x%02x%02x",\n'
    '                   g_ild_hits,(unsigned)g_ild_dirty,g_ild_out[0],g_ild_out[1],g_ild_out[2],g_ild_out[3]); } }\n')

if 'ILDBG hits=' not in s:
    if anchor not in s:
        raise SystemExit('anchor missing')
    s = s.replace(anchor, block, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ILDBG hits=' in io.open(P, encoding='utf-8').read())
