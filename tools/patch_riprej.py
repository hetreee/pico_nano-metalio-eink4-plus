import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 在 ripple_lookup 的合法性检查前打印实参，便于定位 invalid 原因
old = 'if(width!=PN_RIPPLE_COLUMNS || at<base || at-base>=(uintptr_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS || (at-base)%PN_RIPPLE_COLUMNS){active.invalid=true;'
new = ('if(width!=PN_RIPPLE_COLUMNS || at<base || at-base>=(uintptr_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS || (at-base)%PN_RIPPLE_COLUMNS){'
       'ESP_LOGW("RIPREJ","w=%u cols=%d off=%ld rows=%d",(unsigned)width,(int)PN_RIPPLE_COLUMNS,'
       '(long)((at>=base)?(at-base):-1),(int)PN_RIPPLE_ROWS);'
       'active.invalid=true;')

if 'RIPREJ' not in s:
    if old not in s:
        raise SystemExit('anchor not found')
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('RIPREJ added:', 'RIPREJ' in io.open(P, encoding='utf-8').read())
