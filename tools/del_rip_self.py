import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

# 删除 6-18 行区域（计数变量 + rip_self_task + spawn），先确认
blk = '\n'.join(lines[5:18])
assert 'rip_self_task' in blk and 'rip_self_spawn' in blk, blk[:200]

out = []
for i, ln in enumerate(lines, 1):
    if 6 <= i <= 18:          # 自检变量与任务
        continue
    if 's_entered++; rip_self_spawn();' in ln:   # select 内调用
        continue
    if ln.strip() in ('g_rip_sel++;', 'g_rip_sel_ok++;'):
        continue
    out.append(ln)

io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
s = '\n'.join(out)
print('leftover:', [t for t in ('rip_self', 's_entered', 'g_rip_') if t in s])
