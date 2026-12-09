import io
import re

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'exit=%d' not in s:
    s = s.replace('Present mode=%u reason=%s body=%d prepare=%llu ms panel=%llu ms pool=%u/%u',
                  'Present mode=%u reason=%s body=%d exit=%d gc16=%d prepare=%llu ms panel=%llu ms')
    # 在 body_refresh 参数之后插入两个
    s = re.sub(r'\(unsigned\)mode,reason\?\(const char\*\)reason:"\?",\(int\)body_refresh,',
               '(unsigned)mode,reason?(const char*)reason:"?",(int)body_refresh,(int)reading_exit,(int)full_gc16,',
               s, count=1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'exit=%d' in io.open(P, encoding='utf-8').read())
