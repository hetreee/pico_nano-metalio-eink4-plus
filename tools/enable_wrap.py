import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(P, encoding='utf-8').read()
line = 'target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=find_lut_functions")'

if 'wrap=find_lut_functions' not in c:
    c = c.rstrip() + '\n\n# 白推观测：启用 find_lut_functions 包装\n' + line + '\n'
    io.open(P, 'w', encoding='utf-8', newline='\n').write(c)

print('wrap enabled:', 'wrap=find_lut_functions' in io.open(P, encoding='utf-8').read())
