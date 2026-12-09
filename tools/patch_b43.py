import io

R = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if 'g_rip_phases' not in s:
    s = 'unsigned g_rip_phases, g_rip_src_phases;\n' + s
    # begin_ex 里记录相数（carrier 构建之后）
    k = s.find('carrier=(EpdWaveformPhases){.phases=ticks')
    if k > 0:
        e = s.find('\n', k)
        s = s[:e + 1] + '    g_rip_phases = (unsigned)ticks; g_rip_src_phases = (unsigned)source->phases;\n' + s[e + 1:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()
if 'g_rip_phases' not in a:
    a = a.replace('extern unsigned g_rip_arm, g_rip_sel_ok;',
                  'extern unsigned g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases;', 1)
    a = a.replace('ESP_LOGI("RIPSTAT", "arm=%u sel=%u", g_rip_arm, g_rip_sel_ok);',
                  'ESP_LOGI("RIPSTAT", "arm=%u sel=%u ticks=%u src=%u",\n'
                  '                 g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases);', 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('ok:', 'g_rip_phases' in io.open(R, encoding='utf-8').read(),
      'log:', 'ticks=%u src=%u' in io.open(A, encoding='utf-8').read())
