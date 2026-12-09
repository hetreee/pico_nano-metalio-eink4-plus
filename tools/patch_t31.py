import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'HLWAVE' not in s:
    k = s.find('ESP_LOGW("HLCALL"')
    if k < 0:
        raise SystemExit('HLCALL not found')
    # 在 HLCALL 之前插入波形判定
    line_start = s.rfind('\n', 0, k) + 1
    probe = ('    { extern const EpdWaveform E0470_FULL_WAVEFORM; extern const EpdWaveform E0470_WAVEFORM;\n'
             '      ESP_LOGW("HLWAVE", "wf=%p full=%d gl16=%d", (void*)state->waveform,\n'
             '               (int)(state->waveform == &E0470_FULL_WAVEFORM),\n'
             '               (int)(state->waveform == &E0470_WAVEFORM)); }\n')
    s = s[:line_start] + probe + s[line_start:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'HLWAVE' in io.open(P, encoding='utf-8').read())
