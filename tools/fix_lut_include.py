import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\output_common\lut.c'
s = io.open(P, encoding='utf-8', errors='replace').read()
if 'esp_log.h' not in s:
    s = '#include <stdbool.h>\n#include "esp_log.h"\n' + s
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('include:', 'esp_log.h' in io.open(P, encoding='utf-8').read())
