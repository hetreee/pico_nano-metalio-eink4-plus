import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()
if 'esp_log.h' not in s:
    i = s.find('#include')
    j = s.find('\n', i)
    s = s[:j + 1] + '#include "esp_log.h"\n' + s[j + 1:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('include ok:', 'esp_log.h' in io.open(P, encoding='utf-8').read())
