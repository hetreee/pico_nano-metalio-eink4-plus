import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()
n = s.count('format_if_mount_failed=true')
s = s.replace('format_if_mount_failed=true', 'format_if_mount_failed=false')
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('reverted occurrences:', n)
