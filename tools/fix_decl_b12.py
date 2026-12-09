import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

decl = 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n'
s = s.replace(decl, '', 1)                      # 删掉过早的声明
i = s.find('static void ild_task(')
if i > 0 and decl not in s[:i]:
    s = s[:i] + decl + s[i:]                    # 放到 ild_task 之前（已有类型）

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('decl moved:', 'interlace_4bpp_line_scalar' in s)
