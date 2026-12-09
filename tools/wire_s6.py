import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('    else if(ripple_turn && body_refresh && known && !deep_clean'
       ' && pn_device_phase_engine_enabled()){\n'
       '        /* S5: 相位引擎驱动的波纹（底层逐相 × 逐带） */\n'
       '        EpdRect pe = epd_full_screen();\n'
       '        result = (pn_device_phase_refresh_ripple(&hardware.hl, pe, 8, 37) == PN_OK)\n'
       '                     ? EPD_DRAW_SUCCESS : EPD_DRAW_INVALID_CROP;\n'
       '        mode = MODE_GL16;\n'
       '        management_full = false;\n'
       '        reason = "ripple-phase-engine";\n'
       '    }\n')

new = ('    else if(ripple_turn && body_refresh && known && !deep_clean'
       ' && pn_device_phase_engine_enabled()){\n'
       '        /* S6: 驱动原生空间波纹（逐行 LUT + 相位错开），真实底层实现 */\n'
       '        const enum EpdDrawMode wipe_mode = (enum EpdDrawMode)\n'
       '            (MODE_GL16 | MODE_SPATIAL_WIPE_GL | (0u << 13));\n'
       '        result = epd_hl_update_screen_full(&hardware.hl, wipe_mode, 25);\n'
       '        mode = wipe_mode;\n'
       '        management_full = false;\n'
       '        reason = result == EPD_DRAW_SUCCESS ? "ripple-spatial" : "ripple-spatial-fail";\n'
       '    }\n')

if old in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
else:
    print('S5 block not found (maybe already patched)')

print('ok:', 'MODE_SPATIAL_WIPE_GL' in io.open(P, encoding='utf-8').read())
