import io
import re

# 1) app_main.c：删除 wipe 计数变量与自增
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()
a = a.replace('/* 波纹 spatial wipe 结果计数（供周期日志验证） */\n', '')
a = a.replace('unsigned g_wipe_ok, g_wipe_fallback;\n', '')
a = a.replace('            g_wipe_fallback++;\n', '')
a = a.replace('            g_wipe_ok++;\n', '')
io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

# 2) highlevel.c：删除自检全局与赋值
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()
h = re.sub(r'uint32_t g_ild_dirty;[^\n]*\n', '', h, count=1)
h = h.replace('                g_ild_dirty = ildd; g_ild_hits++;\n', '')
h = h.replace('                for (int q = 0; q < 6; q++) g_ild_out[q] = ildup[q];\n', '')
io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

print('app leftover:', 'g_wipe_' in io.open(A, encoding='utf-8').read())
print('hl leftover:', 'g_ild_' in io.open(H, encoding='utf-8').read())
