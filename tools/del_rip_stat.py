import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

assert 'extern unsigned g_rip_arm' in lines[4573], lines[4573]
assert 'static void rip_stat_task' in lines[4574], lines[4574]
assert lines[4583].strip() == '}', lines[4583]
assert 'xTaskCreate(rip_stat_task' in lines[4593], lines[4593]

del lines[4593]          # 创建调用
del lines[4573:4585]     # extern + 函数体

io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print('rip_stat_task remaining:', any('rip_stat_task' in l for l in lines))
