import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'if (h == s_frame_hash && profile != PN_REFRESH_EXIT_GC16) return PN_OK;'

if 'ripple_end-on-exit' not in s:
    if anchor not in s:
        raise SystemExit('anchor missing')
    s = s.replace(anchor,
                  anchor + '\n    if (profile == PN_REFRESH_EXIT_GC16) pn_device_ripple_end(); /* ripple_end-on-exit */',
                  1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ripple_end-on-exit' in io.open(P, encoding='utf-8').read())
