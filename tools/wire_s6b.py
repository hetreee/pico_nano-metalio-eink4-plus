import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old = ('    else if(ripple_turn && body_refresh && known && !deep_clean'
       ' && pn_device_phase_engine_enabled()){\n'
       '        /* S6: 驱动原生空间波纹（逐行 LUT + 相位错开），真实底层实现 */\n'
       '        const enum EpdDrawMode wipe_mode = (enum EpdDrawMode)\n'
       '            (MODE_GL16 | MODE_SPATIAL_WIPE_GL | (0u << 13));\n'
       '        result = epd_hl_update_screen_full(&hardware.hl, wipe_mode, 25);\n'
       '        mode = wipe_mode;\n'
       '        management_full = false;\n'
       '        reason = result == EPD_DRAW_SUCCESS ? "ripple-spatial" : "ripple-spatial-fail";\n'
       '    }\n')

new = ('    else if(ripple_turn && body_refresh && known && !deep_clean){\n'
       '        /* S6: 驱动原生空间波纹（逐行 LUT + 相位错开）；失败自动回退普通 GL16 */\n'
       '        const enum EpdDrawMode wipe_mode = (enum EpdDrawMode)\n'
       '            (MODE_GL16 | MODE_SPATIAL_WIPE_GL | (0u << 13));\n'
       '        result = epd_hl_update_screen_full(&hardware.hl, wipe_mode, 25);\n'
       '        if (result != EPD_DRAW_SUCCESS) {\n'
       '            result = epd_hl_update_screen_full(&hardware.hl, MODE_GL16, 25);\n'
       '            mode = MODE_GL16;\n'
       '            reason = "ripple-fallback";\n'
       '        } else {\n'
       '            mode = wipe_mode;\n'
       '            reason = "ripple-spatial";\n'
       '        }\n'
       '        management_full = false;\n'
       '    }\n')

if old in s:
    s = s.replace(old, new, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
else:
    print('anchor not found')

print('ok:', 'ripple-fallback' in io.open(P, encoding='utf-8').read())
