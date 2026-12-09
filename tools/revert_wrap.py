import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
s = io.open(P, encoding='utf-8').read()

lines = [ln for ln in s.split('\n')
         if 'wrap=find_lut_functions' not in ln and '启用波纹/白推钩子' not in ln]
s = '\n'.join(lines).rstrip() + '\n'
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('wrap removed:', 'wrap=find_lut_functions' not in s)
