import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'pn_device_phase_refresh_ripple' not in s:
    decl = ('extern pn_status_t pn_device_phase_refresh_ripple(EpdiyHighlevelState *hl, EpdRect area,'
            ' int bands, int phases);\n')
    s = s.replace('extern pn_status_t pn_device_phase_refresh(EpdiyHighlevelState *hl, EpdRect area, int phases);\n',
                  'extern pn_status_t pn_device_phase_refresh(EpdiyHighlevelState *hl, EpdRect area, int phases);\n' + decl, 1)

    anchor = '    else if(ripple_turn && body_refresh && known && !deep_clean){'
    k = s.find(anchor)
    if k < 0:
        anchor = '    else if(rippling){'
        k = s.find(anchor)
    if k < 0:
        raise SystemExit('ripple branch anchor missing')

    branch = ('    else if(ripple_turn && body_refresh && known && !deep_clean'
              ' && pn_device_phase_engine_enabled()){\n'
              '        /* S5: 相位引擎驱动的波纹（底层逐相 × 逐带） */\n'
              '        EpdRect pe = epd_full_screen();\n'
              '        result = (pn_device_phase_refresh_ripple(&hardware.hl, pe, 8, 37) == PN_OK)\n'
              '                     ? EPD_DRAW_SUCCESS : EPD_DRAW_INVALID_CROP;\n'
              '        mode = MODE_GL16;\n'
              '        management_full = false;\n'
              '        reason = "ripple-phase-engine";\n'
              '    }\n')
    s = s[:k] + branch + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'pn_device_phase_refresh_ripple' in io.open(P, encoding='utf-8').read())
