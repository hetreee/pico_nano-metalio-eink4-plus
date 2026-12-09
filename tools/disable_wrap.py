import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(P, encoding='utf-8').read()
lines = [ln for ln in c.split('\n')
         if 'wrap=find_lut_functions' not in ln and '白推观测' not in ln]
io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines).rstrip() + '\n')
print('wrap disabled:', 'wrap=find_lut_functions' not in io.open(P, encoding='utf-8').read())
