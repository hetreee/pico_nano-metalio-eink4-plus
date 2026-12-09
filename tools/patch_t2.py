import io

R = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if 'g_rip_lk' not in s:
    s = 'unsigned g_rip_lk, g_rip_lk_bad, g_rip_rows_null, g_rip_band_max;\n' + s
    # 在 ripple_lookup 入口计数
    k = s.find('static void IRAM_ATTR ripple_lookup(')
    b = s.find('{', k) + 1
    s = s[:b] + ('\n    g_rip_lk++; if (!active.rows) g_rip_rows_null++;'
                 ' { unsigned mx = 0; for (unsigned i = 0; i < PN_RIPPLE_COLUMNS; i++) { (void)i; break; } (void)mx; }') + s[b:]
    # invalid 分支计数
    s = s.replace('active.invalid=true;', 'active.invalid=true; g_rip_lk_bad++;', 1)
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()
if 'g_rip_lk' not in a:
    a = a.replace('extern unsigned g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases;',
                  'extern unsigned g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases;\n'
                  'extern unsigned g_rip_lk, g_rip_lk_bad, g_rip_rows_null;', 1)
    a = a.replace('"arm=%u sel=%u ticks=%u src=%u",',
                  '"arm=%u sel=%u ticks=%u src=%u lk=%u bad=%u rnull=%u",', 1)
    a = a.replace('g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases);',
                  'g_rip_arm, g_rip_sel_ok, g_rip_phases, g_rip_src_phases,\n'
                  '                 g_rip_lk, g_rip_lk_bad, g_rip_rows_null);', 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('ok:', 'g_rip_lk' in io.open(R, encoding='utf-8').read(),
      'log:', 'rnull=%u' in io.open(A, encoding='utf-8').read())
