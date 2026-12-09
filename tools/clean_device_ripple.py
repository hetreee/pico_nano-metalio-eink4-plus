import io
import re

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 1) 删除计数变量与统计函数
s = s.replace('unsigned g_rip_phases, g_rip_src_phases;\n', '')
s = s.replace('unsigned g_rip_arm, g_rip_sel_ok;\n', '')
s = re.sub(r'unsigned g_rip_sel, g_rip_rej_armed, g_rip_rej_hook, g_rip_rej_mode;\n'
           r'void pn_device_ripple_stats\([^)]*\)\s*\{[^}]*\}\n', '', s)

# 2) 删除计数自增
s = s.replace('    g_rip_arm++;\n', '')
s = s.replace('    g_rip_phases = (unsigned)ticks; g_rip_src_phases = (unsigned)source->phases;\n', '')
s = s.replace('        if(!active.armed)g_rip_rej_armed++;\n', '')
s = s.replace('        else if(!build || !lookup || !*build || !*lookup || !(mode&PACKING_1PPB_DIFFERENCE))g_rip_rej_hook++;\n', '')
s = s.replace('        else g_rip_rej_mode++;\n', '')

# 3) 删除 RIPREJ 日志调用
s = re.sub(r'ESP_LOGW\("RIPREJ"[^;]*;\s*', '', s)

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
left = [t for t in ('RIPREJ', 'g_rip_', 'pn_device_ripple_stats') if t in s]
print('leftover:', left)
