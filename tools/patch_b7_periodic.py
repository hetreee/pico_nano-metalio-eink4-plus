import io
import re

# ---------- 1) highlevel.c：把日志改成写全局变量 ----------
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

if 'g_ild_dirty' not in h:
    # 定义全局
    i = h.find('#include')
    j = h.find('\n', i)
    h = h[:j + 1] + ('uint32_t g_ild_dirty; uint8_t g_ild_out[6]; unsigned g_ild_hits; '
                     'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n') + h[j + 1:]

    # 替换 dump 里的日志为赋值
    old = re.search(r'            if \(ildd\) \{.*?\n            \}\n', h, re.S)
    if not old:
        raise SystemExit('dump body not found')
    new = ('            if (ildd) {\n'
           '                g_ild_dirty = ildd; g_ild_hits++;\n'
           '                for (int q = 0; q < 6; q++) g_ild_out[q] = ildup[q];\n'
           '            }\n')
    h = h[:old.start()] + new + h[old.end():]
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

# ---------- 2) app_main.c：周期日志带出 ----------
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()

old_hl = ('else { unsigned rs, ra, rh, rm; void pn_device_ripple_stats(unsigned*,unsigned*,unsigned*,unsigned*);')
if 'g_ild_dirty' not in a and old_hl in a:
    a = a.replace(old_hl,
                  ('else { extern uint32_t g_ild_dirty; extern uint8_t g_ild_out[6]; extern unsigned g_ild_hits;\n'
                   '        unsigned rs, ra, rh, rm; void pn_device_ripple_stats(unsigned*,unsigned*,unsigned*,unsigned*);'), 1)
    a = a.replace('rs,ra,rh,rm); }',
                  ('rs,ra,rh,rm);\n'
                   '        ESP_LOGI(TAG,"ILDBG hits=%u dirty=%u out=%02x%02x%02x%02x%02x%02x",\n'
                   '                 g_ild_hits,(unsigned)g_ild_dirty,g_ild_out[0],g_ild_out[1],g_ild_out[2],\n'
                   '                 g_ild_out[3],g_ild_out[4],g_ild_out[5]); }'), 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('done:', 'g_ild_dirty' in io.open(H, encoding='utf-8').read(),
      'ILDBG' in io.open(A, encoding='utf-8').read())
