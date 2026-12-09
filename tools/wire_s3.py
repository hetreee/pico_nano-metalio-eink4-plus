import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'phase_engine' not in s:
    # 1) 声明
    decl = ('\n/* 自研相位引擎（默认关闭） */\n'
            'extern bool pn_device_phase_engine_enabled(void);\n'
            'extern pn_status_t pn_device_phase_refresh(EpdiyHighlevelState *hl, EpdRect area, int phases);\n')
    i = s.find('#include')
    j = s.find('\n', i)
    s = s[:j + 1] + decl + s[j + 1:]

    # 2) 在退出阅读分支前插入相位引擎路径
    anchor = '    else if(reading_exit){'
    k = s.find(anchor)
    if k < 0:
        raise SystemExit('exit branch not found')
    branch = ('    else if(reading_exit && pn_device_phase_engine_enabled()){\n'
              '        /* S3: 逐相驱动（底层相位推进），默认关闭 */\n'
              '        EpdRect pe_area = epd_full_screen();\n'
              '        result = (pn_device_phase_refresh(&hardware.hl, pe_area, 48) == PN_OK)\n'
              '                     ? EPD_DRAW_SUCCESS : EPD_DRAW_FAILED;\n'
              '        management_full = true;\n'
              '        reason = "exit-phase-engine";\n'
              '    }\n')
    s = s[:k] + branch + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'phase_engine' in io.open(P, encoding='utf-8').read())
