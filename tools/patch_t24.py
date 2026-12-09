import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'bool reading_exit=profile==PN_REFRESH_EXIT_GC16;'
i = s.find(anchor)
if i < 0:
    raise SystemExit('anchor missing')

decl = s.find('shelf_draw_valid')
print('decl before anchor:', 0 <= decl < i)

if 'exit-invalidate' not in s:
    s = s.replace(anchor, anchor + ' if(reading_exit){shelf_draw_valid=false;} /* exit-invalidate */', 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'exit-invalidate' in io.open(P, encoding='utf-8').read())
