import io
import re

# ---------- ① render.c：_epd_interlace_line 的 8bpp 分支 ----------
R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if '8bpp：每像素 1 字节' not in s:
    m = re.search(r'(_epd_interlace_line\(\s*const uint8_t\* to[^)]*\)\s*\{)', s, re.S)
    if not m:
        raise SystemExit('interlace_line def not found')
    branch = (m.group(1) + '\n'
              '    if (epd_get_diff_8bpp()) {\n'
              '        /* 8bpp：每像素 1 字节 = (to<<4)|from，正好填满 offset*2 的布局 */\n'
              '        return interlace_4bpp_line_scalar(to, from, interlaced, col_dirtyness, fb_width) != 0;\n'
              '    }\n')
    s = s[:m.start(1)] + branch + s[m.end(1):]
    # 确保声明可见（同文件已定义则跳过）
    if 'uint32_t interlace_4bpp_line_scalar' not in s:
        i = s.find('#include')
        j = s.find('\n', i)
        s = s[:j + 1] + 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n' + s[j + 1:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

# ---------- ② render_context.c：bytes_per_line ----------
C = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\render_context.c'
c = io.open(C, encoding='utf-8', errors='replace').read()

old = '*bytes_per_line = (area.width / 8 + (area.width % 8 > 0));'
new = ('*bytes_per_line = epd_get_diff_8bpp() ? area.width\n'
       '        : (area.width / 8 + (area.width % 8 > 0));')

if 'epd_get_diff_8bpp' not in c and old in c:
    c = c.replace(old, new, 1)
    io.open(C, 'w', encoding='utf-8', newline='\n').write(c)

print('render:', '8bpp：每像素 1 字节' in io.open(R, encoding='utf-8').read(),
      ' ctx:', 'epd_get_diff_8bpp' in io.open(C, encoding='utf-8').read())
