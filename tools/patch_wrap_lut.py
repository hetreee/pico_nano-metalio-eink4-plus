import io

P = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
s = io.open(P, encoding='utf-8').read()

add = ('\n# 启用波纹/白推钩子：device_ripple.c 通过 __wrap_find_lut_functions 注入\n'
       'target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=find_lut_functions")\n')

if '--wrap=find_lut_functions' not in s:
    s = s.rstrip() + '\n' + add
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('wrap flag added')
else:
    print('already present')
