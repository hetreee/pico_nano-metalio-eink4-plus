import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

start = s.find('        ESP_LOGI(TAG, "ILDBG hits=%u dirty=%u out=%02x%02x%02x%02x",')
if start < 0:
    raise SystemExit('ILDBG log not found')
end = s.find(';', s.find('g_ild_out[3]', start)) + 1

selftest = '''        {
            /* 自检：目标黑(0)、其余白；原帧全白 → 期望 out[0]=0x0F, out[1]=0xFF */
            static uint8_t t_to[16]   = {0x0F,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
            static uint8_t t_from[16] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
            uint8_t ilout[32]; uint8_t ilcol[16] = {0};
            uint32_t ild = interlace_4bpp_line_scalar(t_to, t_from, ilout, ilcol, 32);
            ESP_LOGI(TAG, "ILDBG d=%u out0=%02x out1=%02x out2=%02x",
                     (unsigned)ild, ilout[0], ilout[1], ilout[2]);
        }'''

s = s[:start] + selftest + s[end:]
if 'uint32_t interlace_4bpp_line_scalar' not in s:
    i = s.find('#include')
    j = s.find('\n', i)
    s = s[:j + 1] + 'uint32_t interlace_4bpp_line_scalar(const uint8_t*,const uint8_t*,uint8_t*,uint8_t*,int);\n' + s[j + 1:]

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('selftest inserted:', 'ILDBG d=' in s)
