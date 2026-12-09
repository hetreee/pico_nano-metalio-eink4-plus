import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

# 1-based 行号（依据人工核对）
assert 'extern uint32_t g_ild_dirty' in lines[4572], lines[4572]
assert 'static void ild_task' in lines[4574], lines[4574]
assert 'xTaskCreate(ild_task' in lines[4612], lines[4612]

# 从后往前删，避免行号偏移
del lines[4612:4614]     # 4613-4614：ild_task 创建 + 日志
del lines[4572:4590]     # 4573-4590：extern 声明 + ild_task 函数 + 空行

io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print('ild_task remaining:', any('ild_task' in l for l in lines))
