import io

# ---------- 1) lut.c：新增 8bpp lookup + 选择 ----------
L = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(L, encoding='utf-8', errors='replace').read()

fn = '''
/* 8bpp 交错输入：(to<<4)|from 每像素 1 字节 → 取 lut[pair] 的 2bit，4 像素打包 1 字节 */
void IRAM_ATTR calc_epd_input_8bpp_1k(const uint32_t* ld, uint8_t* epd_input,
                                      const uint8_t* conversion_lut, uint32_t epd_width) {
    const uint8_t* src = (const uint8_t*)ld;
    const uint32_t n = epd_width >> 2;
    for (uint32_t j = 0; j < n; j++) {
        const uint8_t* p = src + (j << 2);
        epd_input[j] = (uint8_t)((conversion_lut[p[0]] & 3u) |
                                 ((conversion_lut[p[1]] & 3u) << 2) |
                                 ((conversion_lut[p[2]] & 3u) << 4) |
                                 ((conversion_lut[p[3]] & 3u) << 6));
    }
}

'''
if 'calc_epd_input_8bpp_1k' not in s:
    i = s.find('LutFunctionPair find_lut_functions(')
    if i < 0:
        raise SystemExit('find_lut_functions not found')
    s = s[:i] + fn + s[i:]
    io.open(L, 'w', encoding='utf-8', newline='\n').write(s)

print('lut fn added:', 'calc_epd_input_8bpp_1k' in io.open(L, encoding='utf-8').read())
