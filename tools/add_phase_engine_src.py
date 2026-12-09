import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
s = io.open(P, encoding='utf-8').read()

if 'device_phase_engine.c' not in s:
    s = s.replace('"device_wave.c"', '"device_wave.c" "device_phase_engine.c"', 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('added:', 'device_phase_engine.c' in io.open(P, encoding='utf-8').read())
