import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('        ESP_LOGI("RIPSTAT", "arm=%u sel=%u ticks=%u src=%u",\n'
       '                 g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases);')

new = ('        extern unsigned g_wipe_ok, g_wipe_fallback;\n'
       '        ESP_LOGI("RIPSTAT", "arm=%u sel=%u ticks=%u src=%u wipe_ok=%u wipe_fb=%u",\n'
       '                 g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases,\n'
       '                 g_wipe_ok, g_wipe_fallback);')

if old in s and 'wipe_ok=%u' not in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'wipe_ok=%u' in io.open(P, encoding='utf-8').read())
