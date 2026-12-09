import io

H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

if 'ILCMP' not in h:
    k = h.find('diff_area = epd_difference_image_cropped(')
    if k < 0:
        raise SystemExit('diff call missing')
    end = h.find(');', k)
    end = h.find('\n', end) + 1

    block = '''    {
        static unsigned s_cmp;
        if (s_cmp < 4u) {
            s_cmp++;
            uint8_t il[8]; uint8_t col[8] = {0};
            const size_t off = (size_t)200 * (size_t)(epd_width() / 2);
            uint32_t d = interlace_4bpp_line_scalar(state->back_fb + off, state->front_fb + off,
                                                    il, col, 8);
            const uint8_t *m = state->difference_fb + (size_t)200 * (size_t)epd_width();
            ESP_LOGI("ILCMP", "d=%u il=%02x%02x%02x%02x mask=%02x%02x%02x%02x w=%d",
                     (unsigned)d, il[0], il[1], il[2], il[3], m[0], m[1], m[2], m[3], epd_width());
        }
    }
'''
    h = h[:end] + block + h[end:]
    if 'epd_get_diff_8bpp' not in h:
        pass
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

print('ok:', 'ILCMP' in io.open(H, encoding='utf-8').read())
