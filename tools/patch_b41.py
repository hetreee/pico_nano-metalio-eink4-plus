import io

# 1) device_ripple.c：加计数器
R = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if 'g_rip_arm' not in s:
    s = 'unsigned g_rip_arm, g_rip_sel_ok;\n' + s
    # begin_ex 入口计数
    k = s.find('bool pn_device_ripple_begin_ex(')
    if k > 0:
        b = s.find('{', k) + 1
        s = s[:b] + '\n    g_rip_arm++;' + s[b:]
    # select 成功计数
    s = s.replace('    *build=ripple_build;*lookup=ripple_lookup;',
                  '    g_rip_sel_ok++;\n    *build=ripple_build;*lookup=ripple_lookup;', 1)
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

# 2) app_main.c：把计数并入已能输出的 ECHSEL 行
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()

old = 'ESP_LOGI("ECHSEL", "mode=0x%X size=%u eight=%d bpw=%d",'
new = ('ESP_LOGI("ECHSEL", "mode=0x%X size=%u eight=%d bpw=%d arm=%u sel=%u",')

if 'arm=%u sel=%u' not in a and old in a:
    a = a.replace(old, new, 1)
    k = a.find(new)
    end = a.find(');', k) + 2
    seg = a[k:end]
    seg2 = seg.replace('g_lutsel_mode, g_lutsel_size, g_lutsel_eight, g_bufpar_w);',
                       'g_lutsel_mode, g_lutsel_size, g_lutsel_eight, g_bufpar_w,\n'
                       '                   g_rip_arm, g_rip_sel_ok);')
    a = a[:k] + seg2 + a[end:]
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('rip counters:', 'g_rip_arm' in io.open(R, encoding='utf-8').read(),
      'log:', 'arm=%u sel=%u' in io.open(A, encoding='utf-8').read())
