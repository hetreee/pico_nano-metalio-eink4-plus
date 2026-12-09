import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'ILDBG' in s:
    print('already has ILDBG')
else:
    # 1) 声明
    decl = 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n'
    i = s.find('#include')
    j = s.find('\n', i)
    s = s[:j + 1] + decl + s[j + 1:]

    # 2) 在 update_area 的差分调用之后插入 dump
    k = s.find('diff_area = epd_difference_image_cropped(')
    if k < 0:
        raise SystemExit('diff call not found')
    end = s.find(');', k)
    end = s.find('\n', end) + 1

    dump = '''    {
        static bool s_dumped;
        if (!s_dumped) {
            uint8_t ildup[16]; uint8_t ildcol[8] = {0};
            const size_t ild_stride = (size_t)(epd_width() / 2);
            uint32_t ildd = interlace_4bpp_line_scalar(
                state->back_fb + (size_t)200 * ild_stride,
                state->front_fb + (size_t)200 * ild_stride,
                ildup, ildcol, 16);
            if (ildd) {
                s_dumped = true;
                ESP_LOGW("ILDBG", "dirty=%u out=%02x %02x %02x %02x %02x %02x",
                         (unsigned)ildd, ildup[0], ildup[1], ildup[2], ildup[3], ildup[4], ildup[5]);
            }
        }
    }
'''
    s = s[:end] + dump + s[end:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('dump inserted')
