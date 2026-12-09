import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(P, encoding='utf-8').read()
line = 'target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=find_lut_functions")'
if 'wrap=find_lut_functions' not in c:
    c = c.rstrip() + '\n\n# 启用白推/波纹钩子（device_ripple.c 的 __wrap_find_lut_functions）\n' + line + '\n'
    io.open(P, 'w', encoding='utf-8', newline='\n').write(c)
print('wrap:', 'wrap=find_lut_functions' in io.open(P, encoding='utf-8').read())
