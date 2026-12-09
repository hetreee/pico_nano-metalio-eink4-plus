import io

p = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(p, encoding='utf-8', errors='replace').read()

old = 'ESP_LOGE("epdiy", "no output lookup method found for your mode and LUT size!");'
new = ('ESP_LOGE("DRAWBASE", "mode=0x%X lut_size=%u pack=%d", (unsigned)mode,'
       ' (unsigned)render_context.conversion_lut_size, (int)((mode >> 8) & 0xF));\n        '
       'ESP_LOGE("epdiy", "no output lookup method found for your mode and LUT size!");')

if 'DRAWBASE' not in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print('patched')
else:
    print('already')
