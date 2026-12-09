import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'GL16 only' not in s:
    k = s.find('bool pn_device_ripple_begin_ex(')
    if k < 0:
        raise SystemExit('begin_ex not found')
    b = s.find('{', k) + 1
    guard = ('\n    /* GL16 only：白推只用于 GL16，GC16/DU 直接拒绝，避免波形相数不匹配 */\n'
             '    if((mode&0x3f)!=GL16_TYPE)return false;\n')
    s = s[:b] + guard + s[b:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'GL16 only' in io.open(P, encoding='utf-8').read())
