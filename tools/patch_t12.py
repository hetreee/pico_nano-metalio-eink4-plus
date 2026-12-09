import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = 'for(unsigned v=0;v<16;v++)active.tables[b][v<<4|v]=0;'
new = 'for(unsigned v=0;v<16;v++)((uint8_t *)active.tables[b])[v<<4|v]=0;'

if old in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('fixed:', new in io.open(P, encoding='utf-8').read())
