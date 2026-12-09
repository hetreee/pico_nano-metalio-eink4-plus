import io

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()

# 1) 打开开关并移到函数开头
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
b = b.replace('epd_set_diff_8bpp(true);   /* 白推：启用 8bpp 交错差分层 */\n    ', '', 1)

if 'EARLY_SWITCH' not in b:
    k = b.find('esp_err_t read_pico_init(')
    if k > 0:
        body = b.find('{', k) + 1
        b = b[:body] + '\n    epd_set_diff_8bpp(true);   /* EARLY_SWITCH：最早处开启 8bpp */' + b[body:]

io.open(B, 'w', encoding='utf-8', newline='\n').write(b)
print('early:', 'EARLY_SWITCH' in io.open(B, encoding='utf-8').read())
