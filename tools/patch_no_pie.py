import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = '(enum EpdDrawMode)ripple_mode'
new = '(enum EpdDrawMode)(ripple_mode | 0x800u)   /* MODE_FORCE_NO_PIE：走逐行查表，波纹/LUT 需要 */'

if old in s and 'MODE_FORCE_NO_PIE：走逐行查表' not in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('patched:', 'MODE_FORCE_NO_PIE：走逐行查表' in io.open(P, encoding='utf-8').read())
