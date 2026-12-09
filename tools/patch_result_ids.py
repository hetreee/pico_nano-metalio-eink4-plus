import io

SRC = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
src = io.open(SRC, encoding='utf-8', errors='replace').read().split('\n')

start = None
for i, line in enumerate(src):
    if line.startswith('static pn_status_t present_panel'):
        start = i
        break
if start is None:
    raise SystemExit('present_panel not found')

end = len(src)
for i in range(start + 1, len(src)):
    if src[i].startswith('static void reader_open_result'):
        end = i
        break

count = 0
i = start
while i < end:
    line = src[i]
    if 'result=' in line and 'RID' not in line:
        indent = line[:len(line) - len(line.lstrip())]
        count += 1
        log = indent + 'ESP_LOGW("RID", "R' + str(count) + '=%u", (unsigned)result);'
        src.insert(i + 1, log)
        end += 1
        i += 1
    i += 1

io.open(SRC, 'w', encoding='utf-8', newline='\n').write('\n'.join(src))
print('instrumented', count)
