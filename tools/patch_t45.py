import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

anchor = 'memset(carrier_luts,0,sizeof carrier_luts);memcpy(carrier_luts,source->luts,(size_t)source->phases*16u*4u);'

if 'HOLD_FILL' not in s:
    if anchor not in s:
        raise SystemExit('carrier_luts init not found')
    add = (anchor +
           '\n    /* HOLD_FILL: 超出源相数的相位用最后一相填充，避免空表导致刷新不完整 */\n'
           '    {\n'
           '        const unsigned total = (unsigned)(sizeof carrier_luts / sizeof carrier_luts[0]);\n'
           '        if (source->phases > 0u && source->phases < total) {\n'
           '            for (unsigned f = source->phases; f < total; f++)\n'
           '                memcpy(&carrier_luts[f][0][0], &carrier_luts[source->phases - 1u][0][0], 64u);\n'
           '        }\n'
           '    }')
    s = s.replace(anchor, add, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'HOLD_FILL' in io.open(P, encoding='utf-8').read())
