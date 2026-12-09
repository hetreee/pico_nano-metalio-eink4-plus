import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'rails_deadline_ms=now_ms()+RAILS_IDLE_MS;pn_device_power_busy(PN_POWER_RAILS,true);'

add = anchor + '''
    /* 残影治理：连续局部刷新会累积残影，达到阈值后安排下一帧做一次深度清屏。 */
    {
        static unsigned s_partials;
        if (panel_known && !full_gc16 && ++s_partials >= 6) {
            s_partials = 0;
            atomic_store(&deep_clean_pending, true);
        } else if (full_gc16) {
            s_partials = 0;
        }
    }'''

if '残影治理' not in s:
    if anchor not in s:
        raise SystemExit('anchor not found')
    s = s.replace(anchor, add, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('ghost counter added')
else:
    print('already')
