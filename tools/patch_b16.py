import io

H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

h = h.replace('if (s_cmp < 4u) {', 'if (s_cmp < 400u) {', 1)
h = h.replace('            ESP_LOGI("ILCMP"', '            if (d) ESP_LOGI("ILCMP"', 1)

io.open(H, 'w', encoding='utf-8', newline='\n').write(h)
print('limit400:', 's_cmp < 400u' in h, ' ifd:', 'if (d) ESP_LOGI("ILCMP"' in h)
