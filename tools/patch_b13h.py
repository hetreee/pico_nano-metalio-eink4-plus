import io

A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()

old = ('            extern const uint8_t* g_dbg_back; extern const uint8_t* g_dbg_front;\n'
       '            extern const uint8_t* g_dbg_diff; extern int g_dbg_stride;\n')
new = old + ('            ESP_LOGI(TAG, "ILPTR back=%p diff=%p stride=%d",\n'
             '                     (void*)g_dbg_back, (void*)g_dbg_diff, g_dbg_stride);\n')

if 'ILPTR' not in a and old in a:
    a = a.replace(old, new, 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)
print('ok:', 'ILPTR' in io.open(A, encoding='utf-8').read())
