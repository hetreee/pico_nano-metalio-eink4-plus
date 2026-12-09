import io

# 1) lut.c: 记录选择
L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()
if 'g_lutsel_mode' not in s:
    a = 'LutFunctionPair find_lut_functions(enum EpdDrawMode mode, uint32_t lut_size) {'
    s = s.replace(a, a + '\n    g_lutsel_mode = (unsigned)mode; g_lutsel_size = lut_size; g_lutsel_eight = epd_get_diff_8bpp() ? 1 : 0;', 1)
    s = 'unsigned g_lutsel_mode, g_lutsel_size; int g_lutsel_eight;\n' + s
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

# 2) render_context.c: 记录行宽
C = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\render_context.c'
c = io.open(C, encoding='utf-8', errors='replace').read()
if 'g_bufpar_w' not in c:
    old = '*bytes_per_line = epd_get_diff_8bpp() ? area.width'
    c = c.replace(old, 'g_bufpar_w = (int)area.width;\n    ' + old, 1)
    c = 'int g_bufpar_w;\n' + c
    io.open(C, 'w', encoding='utf-8', newline='\n').write(c)

# 3) app_main.c: 在 Menu clean 日志后追加
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a2 = io.open(A, encoding='utf-8', errors='replace').read()
if 'ECHSEL' not in a2:
    k = a2.find('Menu clean waveform=')
    if k > 0:
        start = a2.rfind('ESP_LOG', 0, k)
        end = a2.find(';', k) + 1
        add = ('\n        { extern unsigned g_lutsel_mode, g_lutsel_size; extern int g_lutsel_eight; '
               'extern int g_bufpar_w;\n'
               '          ESP_LOGI("ECHSEL", "mode=0x%X size=%u eight=%d bpw=%d",\n'
               '                   g_lutsel_mode, g_lutsel_size, g_lutsel_eight, g_bufpar_w); }')
        a2 = a2[:end] + add + a2[end:]
        io.open(A, 'w', encoding='utf-8', newline='\n').write(a2)

print('ok:', 'ECHSEL' in io.open(A, encoding='utf-8').read(),
      'lut:', 'g_lutsel_mode' in io.open(L, encoding='utf-8').read(),
      'ctx:', 'g_bufpar_w' in io.open(C, encoding='utf-8').read())
