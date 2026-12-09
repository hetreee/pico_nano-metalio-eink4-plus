import io

# ---------- 1) render.c：新增标量交错函数 ----------
R = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\render.c'
s = io.open(R, encoding='utf-8', errors='replace').read()

func = '''
/* 4bpp to/from → 8bpp 交错：out[x] = (to<<4)|from；同时写 dirty 掩码。RISC-V 标量版。 */
static uint32_t interlace_4bpp_line_scalar(const uint8_t *to, const uint8_t *from,
                                           uint8_t *interlaced, uint8_t *col_dirty, int len) {
    uint32_t dirty = 0;
    for (int x = 0; x < len; x++) {
        const uint8_t t = (x & 1) ? (to[x >> 1] >> 4) : (to[x >> 1] & 0x0F);
        const uint8_t f = (x & 1) ? (from[x >> 1] >> 4) : (from[x >> 1] & 0x0F);
        const uint8_t d = (uint8_t)(t ^ f);
        col_dirty[x >> 1] |= (uint8_t)(d << (4 * (x & 1)));
        dirty |= d;
        interlaced[x] = (uint8_t)((t << 4) | f);
    }
    return dirty;
}

'''
if 'interlace_4bpp_line_scalar' not in s:
    anchor = 'EpdRect epd_difference_image_cropped('
    i = s.find(anchor)
    if i < 0:
        raise SystemExit('render anchor missing')
    s = s[:i] + func + s[i:]
    io.open(R, 'w', encoding='utf-8', newline='\n').write(s)

# ---------- 2) highlevel.c：一次性 dump ----------
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

dump = '''    {
        static bool s_dumped;
        if (!s_dumped) {
            s_dumped = true;
            uint8_t out[16]; uint8_t col[8] = {0};
            uint32_t d = interlace_4bpp_line_scalar(state->back_fb, state->front_fb, out, col, 16);
            ESP_LOGW("ILDBG", "dirty=%u out=%02x %02x %02x %02x %02x %02x %02x %02x",
                     (unsigned)d, out[0], out[1], out[2], out[3], out[4], out[5], out[6], out[7]);
        }
    }
'''
if 'ILDBG' not in h:
    anchor = '    if (!equalize_black && (diff_area.height == 0 || diff_area.width == 0)) {'
    if anchor not in h:
        raise SystemExit('highlevel anchor missing')
    h = h.replace(anchor, dump + anchor, 1)
    if 'uint32_t interlace_4bpp_line_scalar' not in h:
        j = h.find('#include')
        k = h.find('\n', j)
        h = h[:k + 1] + 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n' + h[k + 1:]
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

print('patched:', 'interlace_4bpp_line_scalar' in io.open(R, encoding='utf-8').read(),
      'ILDBG' in io.open(H, encoding='utf-8').read())
