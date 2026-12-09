import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 1) 计数器定义（放在相位引擎声明附近）
if 'g_wipe_ok' not in s:
    decl = ('\n/* 波纹 spatial wipe 结果计数（供周期日志验证） */\n'
            'unsigned g_wipe_ok, g_wipe_fallback;\n')
    s = s.replace('extern bool pn_device_phase_engine_enabled(void);\n',
                  'extern bool pn_device_phase_engine_enabled(void);\n' + decl, 1)

# 2) 分支内计数
s = s.replace('            reason = "ripple-fallback";',
              '            g_wipe_fallback++;\n            reason = "ripple-fallback";', 1)
s = s.replace('            reason = "ripple-spatial";',
              '            g_wipe_ok++;\n            reason = "ripple-spatial";', 1)

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('ok:', 'g_wipe_ok' in io.open(P, encoding='utf-8').read())
