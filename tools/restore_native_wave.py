import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

lines = s.split('\n')
for i, line in enumerate(lines):
    if '&MY_WAVEFORM' in line:
        lines[i] = line.replace('&MY_WAVEFORM',
                                '&E0470_FULL_WAVEFORM' if 'full_gc16' in line else '&E0470_WAVEFORM')
s = '\n'.join(lines)

if 'extern const EpdWaveform E0470_WAVEFORM' not in s:
    i = s.find('#include')
    j = s.find('\n', i)
    s = (s[:j + 1] +
         'extern const EpdWaveform E0470_WAVEFORM;\nextern const EpdWaveform E0470_FULL_WAVEFORM;\n' +
         s[j + 1:])

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('MY_WAVEFORM left:', s.count('MY_WAVEFORM'), ' E0470 refs:', s.count('E0470_'))
