import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'WF_FALLBACK' not in s:
    k = s.find('    err = epd_draw_base(')
    if k < 0:
        raise SystemExit('draw_base anchor missing')
    guard = '''    {
        extern const EpdWaveform E0470_FULL_WAVEFORM;
        extern const EpdWaveform E0470_WAVEFORM;
        /* WF_FALLBACK: 未知波形指针回落到 GL16 默认波形 */
        if (state->waveform != &E0470_FULL_WAVEFORM && state->waveform != &E0470_WAVEFORM) {
            state->waveform = (mode & MODE_UNKNOWN_WAVEFORM) == MODE_GC16
                                  ? &E0470_FULL_WAVEFORM : &E0470_WAVEFORM;
        }
    }
'''
    s = s[:k] + guard + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'WF_FALLBACK' in io.open(P, encoding='utf-8').read())
