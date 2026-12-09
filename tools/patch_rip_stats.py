import io

# 1) device_ripple.c：累计计数 + 导出查询接口
P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'bool pn_device_ripple_select(int mode,pn_ripple_build_fn *build,pn_ripple_lookup_fn *lookup){'
if 'g_rip_sel' not in s:
    s = s.replace(anchor,
                  'unsigned g_rip_sel, g_rip_rej_armed, g_rip_rej_hook, g_rip_rej_mode;\n'
                  'void pn_device_ripple_stats(unsigned *sel, unsigned *rea, unsigned *reh, unsigned *rem) {\n'
                  '    if (sel) *sel = g_rip_sel;\n'
                  '    if (rea) *rea = g_rip_rej_armed;\n'
                  '    if (reh) *reh = g_rip_rej_hook;\n'
                  '    if (rem) *rem = g_rip_rej_mode;\n'
                  '}\n' + anchor, 1)

    old = ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
           '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode)return false;')
    new = ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
           '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode){\n'
           '        if(!active.armed)g_rip_rej_armed++;\n'
           '        else if(!build || !lookup || !*build || !*lookup || !(mode&PACKING_1PPB_DIFFERENCE))g_rip_rej_hook++;\n'
           '        else g_rip_rej_mode++;\n'
           '        return false;\n    }\n    g_rip_sel++;')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

# 2) app_main.c：在周期性 Input health 行里输出
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()
old_hl = 'else ESP_LOGI(TAG,"Input health reads=%u errors=%u events=%u touch_wake=%d",reads,errors,sent,(int)async_port.touch_wake);'

if 'rip_sel=' not in a:
    new_hl = ('else { unsigned rs, ra, rh, rm; void pn_device_ripple_stats(unsigned*,unsigned*,unsigned*,unsigned*);\n'
              '        pn_device_ripple_stats(&rs,&ra,&rh,&rm);\n'
              '        ESP_LOGI(TAG,"Input health reads=%u errors=%u events=%u touch_wake=%d rip_sel=%u rej_armed=%u rej_hook=%u rej_mode=%u",\n'
              '                 reads,errors,sent,(int)async_port.touch_wake,rs,ra,rh,rm); }')
    a = a.replace(old_hl, new_hl, 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('stats wired')
