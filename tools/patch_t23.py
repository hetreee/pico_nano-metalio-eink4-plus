import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'GC16 全刷档' not in s:
    old = ('        MODE_PACKING_1PPB_DIFFERENCE | MODE_SKIP_UNCHANGED | mode,\n'
           '        temperature,\n'
           '        equalize_black ? NULL : state->dirty_lines,\n'
           '        equalize_black ? NULL : state->dirty_columns,')
    new = ('        /* GC16 全刷档：不跳过未变像素、不用脏掩码，保证整屏被驱动 */\n'
           '        (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16\n'
           '            ? (MODE_PACKING_1PPB_DIFFERENCE | mode)\n'
           '            : (MODE_PACKING_1PPB_DIFFERENCE | MODE_SKIP_UNCHANGED | mode),\n'
           '        temperature,\n'
           '        (equalize_black || (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16) ? NULL : state->dirty_lines,\n'
           '        (equalize_black || (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16) ? NULL : state->dirty_columns,')
    if old not in s:
        raise SystemExit('anchor missing')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'GC16 全刷档' in io.open(P, encoding='utf-8').read())
