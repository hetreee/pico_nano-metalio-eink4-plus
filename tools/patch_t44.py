import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = 'reason="reading-exit-gc16"'
new = 'reason="exit-A"'

if 'reason="exit-A"' not in s and old in s:
    s = s.replace(old, new)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('marked:', 'reason="exit-A"' in io.open(P, encoding='utf-8').read())
