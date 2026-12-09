import io

p = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(p, encoding='utf-8', errors='replace').read()

old = ('    // Full/recovery draws intentionally retain same-color conditioning pulses.\n'
       '    mode &= ~MODE_SKIP_UNCHANGED;')

new = ('    // 本机波形表只有“跳过未变”组合的 LUT；full 路径保留该标志，避免 LOOKUP_NOT_IMPLEMENTED。\n'
       '    // This panel\'s waveform only provides the SKIP_UNCHANGED LUT combination, so keep it here.')

if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
    print('patched')
else:
    print('anchor not found')
