import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

start = s.find('if(!active.armed || !build || !lookup || !*build || !*lookup || ')
end = s.find('active.build=*build;', start)
if start > 0 and end > 0:
    s = (s[:start]
         + ('if(!active.armed || !build || !lookup || !*build || !*lookup || '
            '!(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode)return false;\n    ')
         + s[end:])
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('RIPDBG removed:', 'RIPDBG' not in io.open(P, encoding='utf-8').read())
