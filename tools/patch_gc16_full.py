import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('        MODE_PACKING_1PPB_DIFFERENCE | MODE_SKIP_UNCHANGED | mode,\n'
       '        temperature,\n'
       '        equalize_black ? NULL : state->dirty_lines,\n'
       '        equalize_black ? NULL : state->dirty_columns,')

new = ('        /* GC16 是全刷档：不能跳过未变像素，也不要脏行掩码，否则旧内容不被推白 → 残影。 */\n'
       '        (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16\n'
       '            ? (MODE_PACKING_1PPB_DIFFERENCE | mode)\n'
       '            : (MODE_PACKING_1PPB_DIFFERENCE | MODE_SKIP_UNCHANGED | mode),\n'
       '        temperature,\n'
       '        (equalize_black || (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16) ? NULL : state->dirty_lines,\n'
       '        (equalize_black || (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16) ? NULL : state->dirty_columns,')

if 'GC16 是全刷档' not in s:
    if old not in s:
        raise SystemExit('anchor not found')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('GC16 full-drive patch applied')
else:
    print('already patched')
