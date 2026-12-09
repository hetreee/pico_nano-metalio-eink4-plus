import io
import re

R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

if 'ILBASE' not in s:
    m = re.search(r'EpdRect epd_difference_image_base\(\s*const uint8_t\* to,\s*const uint8_t\* from,', s)
    if not m:
        raise SystemExit('base fn not found')
    # 在该函数体第一行插入探针
    body = s.find('{', m.end())
    probe = '''
    {
        static unsigned s_probe;
        if (s_probe < 20u) {
            s_probe++;
            extern uint32_t interlace_4bpp_line_scalar(const uint8_t*, const uint8_t*,
                                                       uint8_t*, uint8_t*, int);
            uint8_t il[8]; uint8_t col[8] = {0};
            uint32_t dd = interlace_4bpp_line_scalar(to, from, il, col, 8);
            ESP_LOGI("ILBASE", "n=%u d=%u to=%02x%02x%02x%02x from=%02x%02x%02x%02x il=%02x%02x%02x%02x",
                     s_probe, (unsigned)dd, to[0], to[1], to[2], to[3],
                     from[0], from[1], from[2], from[3], il[0], il[1], il[2], il[3]);
        }
    }
'''
    s = s[:body + 1] + probe + s[body + 1:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ILBASE' in io.open(R, encoding='utf-8').read())
