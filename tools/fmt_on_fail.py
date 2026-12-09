import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

lines = s.splitlines()
n = 0
out = []
for line in lines:
    if 'partition_label="data"' in line and 'format_if_mount_failed=false' in line:
        line = line.replace('format_if_mount_failed=false', 'format_if_mount_failed=true')
        n += 1
    out.append(line)

if n:
    io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')

print('patched mounts:', n)
