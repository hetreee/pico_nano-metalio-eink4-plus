import io
import re

R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

decl = 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n'
s = s.replace(decl, '')

# 在 _epd_interlace_line 定义前加前置声明
m = re.search(r'\n[^\n]*_epd_interlace_line\(\s*\n?\s*const uint8_t\* to', s)
if m:
    s = (s[:m.start()] +
         '\nbool epd_get_diff_8bpp(void);\n'
         'uint32_t interlace_4bpp_line_scalar(const uint8_t*, const uint8_t*, uint8_t*, uint8_t*, int);\n' +
         s[m.start():])

io.open(R, 'w', encoding='utf-8', newline='\n').write(s)
print('fixed decl:', s.count('interlace_4bpp_line_scalar(') )
