import io

R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

old = '        if (s_probe < 20u) {\n            s_probe++;'
new = '        if (s_probe < 20u) {'

if old in s:
    s = s.replace(old, new, 1)
    # 只打印有差异的
    s = s.replace('            ESP_LOGI("ILBASE"', '            if (dd) { s_probe++; ESP_LOGI("ILBASE"', 1)
    s = s.replace('il[0], il[1], il[2], il[3]);\n        }', 'il[0], il[1], il[2], il[3]); }\n        }', 1)
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'if (dd) { s_probe++' in io.open(R, encoding='utf-8').read())
