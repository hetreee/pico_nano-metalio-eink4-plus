import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'ripple_end before exit' not in s:
    target = 'present(NULL,&frame,PN_REFRESH_EXIT_GC16)'
    n = s.count(target)
    s = s.replace(target, 'pn_device_ripple_end();present(NULL,&frame,PN_REFRESH_EXIT_GC16)')
    if n == 0:
        # 尝试其它写法
        target2 = 'PN_REFRESH_EXIT_GC16)'
        idx = s.find(target2)
        print('fallback find at', idx)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('replaced', n)

print('has call:', 'pn_device_ripple_end();present' in io.open(P, encoding='utf-8').read())
