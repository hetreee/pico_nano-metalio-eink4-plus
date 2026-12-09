import io

RIP = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(RIP, encoding='utf-8', errors='replace').read()
if 'if(n>=4)' in s:
    s = s.replace('if(n>=4)', 'if(n>=32)', 1)
    io.open(RIP, 'w', encoding='utf-8', newline='\n').write(s)

CM = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(CM, encoding='utf-8').read()
lines = [ln for ln in c.split('\n')
         if 'wrap=find_lut_functions' not in ln and '启用波纹/白推钩子' not in ln]
io.open(CM, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines).rstrip() + '\n')
print('reverted:', 'wrap=find_lut_functions' not in io.open(CM, encoding='utf-8').read())
