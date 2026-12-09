import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

start = s.find('        /* GC16 是全刷档：不能跳过未变像素')
if start < 0:
    raise SystemExit('patch not found')

end = s.find('state->waveform', start)
# 回退到上游原始调用形式
orig = ('        MODE_PACKING_1PPB_DIFFERENCE | MODE_SKIP_UNCHANGED | mode,\n'
        '        temperature,\n'
        '        equalize_black ? NULL : state->dirty_lines,\n'
        '        equalize_black ? NULL : state->dirty_columns,\n'
        '        ')
s = s[:start] + orig + s[end:]
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('reverted to upstream refresh semantics:', 'GC16 是全刷档' not in s)
