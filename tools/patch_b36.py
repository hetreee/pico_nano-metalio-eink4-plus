import io

C = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\render_context.c'
c = io.open(C, encoding='utf-8', errors='replace').read()
c = c.replace('*bytes_per_line = epd_get_diff_8bpp() ? area.width',
              '*bytes_per_line = area.width ? area.width : area.width', 1)
io.open(C, 'w', encoding='utf-8', newline='\n').write(c)

B = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
b = io.open(B, encoding='utf-8', errors='replace').read()
b = b.replace('epd_set_diff_8bpp(false);', 'epd_set_diff_8bpp(true);', 1)
io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

print('hard:', 'area.width ? area.width' in io.open(C, encoding='utf-8').read(),
      'on:', 'epd_set_diff_8bpp(true)' in io.open(B, encoding='utf-8').read())
