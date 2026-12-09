import io

H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

if 's8_stride' not in h:
    k = h.find('a->st->dirty_lines, a->st->dirty_columns);')
    if k < 0:
        raise SystemExit('prep diff call not found')
    end = h.find('\n', k) + 1

    ins = '''    if (epd_get_diff_8bpp()) {
        const size_t s4_stride = (size_t)epd_width() / 2;
        const size_t s8_stride = (size_t)epd_width();
        for (int y8 = full.y; y8 < full.y + full.height; y8++) {
            interlace_4bpp_line_scalar(frame + (size_t)y8 * s4_stride,
                                       a->st->back_fb + (size_t)y8 * s4_stride,
                                       a->diff + (size_t)y8 * s8_stride,
                                       a->st->dirty_columns, epd_width());
        }
    }
'''
    h = h[:end] + ins + h[end:]
    if 'uint32_t interlace_4bpp_line_scalar' not in h:
        j = h.find('#include')
        jj = h.find('\n', j)
        h = h[:jj + 1] + 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n' + h[jj + 1:]
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

# 打开开关
B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('ins:', 's8_stride' in io.open(H, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
