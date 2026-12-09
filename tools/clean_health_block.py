import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

start = None
for i, ln in enumerate(lines):
    if 'extern uint32_t g_ild_dirty' in ln:
        start = i
        break
if start is None:
    raise SystemExit('health extern line not found')

end = start
while 'g_ild_out[3]' not in lines[end]:
    end += 1

clean = ('            else { ESP_LOGI(TAG,"Input health reads=%u errors=%u events=%u touch_wake=%d",\n'
         '                 reads,errors,sent,(int)async_port.touch_wake); }')

lines[start:end + 1] = clean.split('\n')
io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print('cleaned lines', start + 1, '-', end + 1)
