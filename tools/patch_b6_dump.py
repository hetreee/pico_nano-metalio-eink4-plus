import io
import re

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

start = s.find('static bool s_dumped;')
if start < 0:
    raise SystemExit('dump block not found')
start = s.rfind('{', 0, start)          # 包含块起始
end = s.find('ESP_LOGW("ILDBG"', start)
end = s.find('\n', end)                 # 日志行结尾
# 找到该日志行之后的收尾花括号
close1 = s.find('\n', end + 1)
close2 = s.find('\n', close1 + 1)

new_block = '''{
        static bool s_dumped;
        if (!s_dumped) {
            uint8_t out[16]; uint8_t col[8] = {0};
            uint32_t d = interlace_4bpp_line_scalar(state->back_fb + (size_t)200 * (epd_width()/2),
                                                    state->front_fb + (size_t)200 * (epd_width()/2),
                                                    out, col, 16);
            if (d) {
                s_dumped = true;
                ESP_LOGW("ILDBG", "dirty=%u out=%02x %02x %02x %02x %02x %02x",
                         (unsigned)d, out[0], out[1], out[2], out[3], out[4], out[5]);
            }
        }
    }'''

s = s[:start] + new_block + s[close2:]
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('rewritten:', 'if (d) { s_dumped' in s or 'if (d) {' in s)
