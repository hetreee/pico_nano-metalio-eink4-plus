import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

s = s.replace('#include "freertos/task.h"\n#include "freertos/FreeRTOS.h"',
              '#include "freertos/FreeRTOS.h"\n#include "freertos/task.h"')

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

head = s[:400]
print(head)
