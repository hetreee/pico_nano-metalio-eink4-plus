import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

start = None
for i, ln in enumerate(lines):
    if 'extern unsigned g_rip_arm' in ln and 'ECHSEL' not in ln:
        start = i
        break
if start is None:
    raise SystemExit('ECHSEL probe block not found')

end = start
while 'g_rip_arm, g_rip_sel_ok); }' not in lines[end]:
    end += 1

# 保留 ECHSEL 中有用的部分？直接整块删除（这是调试探针）
del lines[start:end + 1]

io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
s = '\n'.join(lines)
print('leftover:', [t for t in ('ECHSEL', 'g_rip_', 'g_lutsel_') if t in s])
