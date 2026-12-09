import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 's_bad_phase' not in s:
    s = s.replace('static unsigned s_entered, s_lk, s_bad, s_rnull;',
                  'static unsigned s_entered, s_lk, s_bad, s_rnull, s_bad_phase;', 1)

    k = s.find('int phase=frame-b*PN_DEVICE_RIPPLE_STEP;')
    if k < 0:
        raise SystemExit('phase line not found')
    e = s.find('\n', k)
    s = s[:e + 1] + ('        if(phase<0 || phase>=(int)active.source->phases)s_bad_phase++;\n') + s[e + 1:]

    s = s.replace('"entered=%u lk=%u bad=%u rnull=%u",',
                  '"entered=%u lk=%u bad=%u rnull=%u bp=%u",', 1)
    s = s.replace('s_entered, s_lk, s_bad, s_rnull);',
                  's_entered, s_lk, s_bad, s_rnull, s_bad_phase);', 1)

    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 's_bad_phase' in io.open(P, encoding='utf-8').read())
