import io

RIP = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(RIP, encoding='utf-8', errors='replace').read()

# 1) 所有段都交给驱动原生 lookup，去掉自行拼包
if 'if(n>=32)' in s:
    s = s.replace('if(n>=32)', 'if(n>=4)', 1)
    io.open(RIP, 'w', encoding='utf-8', newline='\n').write(s)

# 2) 重新启用白推钩子的链接包装
CM = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(CM, encoding='utf-8').read()
if 'wrap=find_lut_functions' not in c:
    c = c.rstrip() + ('\n\n# 启用波纹/白推钩子（device_ripple.c 的 __wrap_find_lut_functions）\n'
                      'target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=find_lut_functions")\n')
    io.open(CM, 'w', encoding='utf-8', newline='\n').write(c)

print('threshold:', 'if(n>=4)' in io.open(RIP, encoding='utf-8').read(),
      ' wrap:', 'wrap=find_lut_functions' in io.open(CM, encoding='utf-8').read())
