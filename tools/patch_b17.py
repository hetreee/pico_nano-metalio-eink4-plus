import io

H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

k = h.find('static unsigned s_cmp;')
if k < 0:
    raise SystemExit('cmp block not found')
start = h.rfind('{', 0, k)
# 花括号匹配找块尾
depth = 0
i = start
while i < len(h):
    if h[i] == '{':
        depth += 1
    elif h[i] == '}':
        depth -= 1
        if depth == 0:
            break
    i += 1
end = i + 1

new = '''{
        static unsigned s_cmp;
        if (s_cmp < 20u) {
            for (int y = 0; y < epd_height(); y += 37) {
                const size_t off = (size_t)y * (size_t)(epd_width() / 2);
                uint8_t il[8]; uint8_t col[8] = {0};
                uint32_t d = interlace_4bpp_line_scalar(state->back_fb + off,
                                                        state->front_fb + off, il, col, 8);
                if (!d) continue;
                s_cmp++;
                const uint8_t *m = state->difference_fb + (size_t)y * (size_t)epd_width();
                ESP_LOGI("ILCMP", "y=%d il=%02x%02x%02x%02x mask=%02x%02x%02x%02x",
                         y, il[0], il[1], il[2], il[3], m[0], m[1], m[2], m[3]);
                break;
            }
        }
    }'''

h = h[:start] + new + h[end:]
io.open(H, 'w', encoding='utf-8', newline='\n').write(h)
print('ok:', 'y += 37' in io.open(H, encoding='utf-8').read())
