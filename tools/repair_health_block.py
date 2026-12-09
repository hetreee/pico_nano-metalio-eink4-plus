import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
lines = io.open(P, encoding='utf-8', errors='replace').read().split('\n')

# 找到被破坏的 else 区块（start: 含 'extern uint32_t g_ild_dirty'，end: 含 'g_ild_out[3]' 行）
start = None
end = None
for i, ln in enumerate(lines):
    if start is None and 'extern uint32_t g_ild_dirty' in ln:
        start = i
    if start is not None and 'g_ild_out[3]' in ln:
        end = i
        break

if start is None or end is None:
    raise SystemExit('broken block not found')

clean = ('            else { unsigned rs, ra, rh, rm; '
         'void pn_device_ripple_stats(unsigned*,unsigned*,unsigned*,unsigned*);\n'
         '        pn_device_ripple_stats(&rs,&ra,&rh,&rm);\n'
         '        ESP_LOGI(TAG,"Input health reads=%u errors=%u events=%u touch_wake=%d '
         'rip_sel=%u rej_armed=%u rej_hook=%u rej_mode=%u",\n'
         '                 reads,errors,sent,(int)async_port.touch_wake,rs,ra,rh,rm); }')

lines[start:end + 1] = clean.split('\n')
io.open(P, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print('repaired lines', start + 1, '-', end + 1)
