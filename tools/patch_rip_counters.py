import io
import re

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 1) 确保计数字符串存在
if 'g_rip_sel' not in s:
    anchor = 'bool pn_device_ripple_select(int mode,pn_ripple_build_fn *build,pn_ripple_lookup_fn *lookup){'
    decl = ('static unsigned g_rip_sel, g_rip_rej_armed, g_rip_rej_hook, g_rip_rej_mode;\n'
            'void pn_device_ripple_stats(unsigned *sel, unsigned *rea, unsigned *reh, unsigned *rem) {\n'
            '    if (sel) *sel = g_rip_sel;\n'
            '    if (rea) *rea = g_rip_rej_armed;\n'
            '    if (reh) *reh = g_rip_rej_hook;\n'
            '    if (rem) *rem = g_rip_rej_mode;\n'
            '}\n')
    s = s.replace(anchor, decl + anchor, 1)

# 2) 把成功的 rip_chk 调用换成计数
s = s.replace('rip_chk("select");', 'g_rip_sel++;')

# 3) 在失败分支计数
old = ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
       '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode){')
if 'g_rip_rej_armed++;' not in s:
    new = old + ('\n        if(!active.armed)g_rip_rej_armed++;\n'
                 '        else if(!build || !lookup || !*build || !*lookup || !(mode&PACKING_1PPB_DIFFERENCE))g_rip_rej_hook++;\n'
                 '        else g_rip_rej_mode++;')
    s = s.replace(old, new, 1)

# 4) 删除多余的空 rip_chk 实现（避免 unused 警告）
s = re.sub(r'static void rip_chk\(const char \*where\) \{.*?\n\}\n', '', s, flags=re.S)

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('counters ok:', 'g_rip_sel' in s, 'rip_chk gone:', 'rip_chk' not in s)
