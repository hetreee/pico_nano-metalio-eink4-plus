import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

decl = ('\n/* 自研相位引擎（默认关闭） */\n'
        'extern bool pn_device_phase_engine_enabled(void);\n'
        'extern pn_status_t pn_device_phase_refresh(EpdiyHighlevelState *hl, EpdRect area, int phases);\n')

# 移除误插入的声明
s = s.replace(decl, '', 1)

# 放到最后一个 #include 之后
last = s.rfind('#include')
end = s.find('\n', last) + 1
if 'pn_device_phase_engine_enabled' not in s[end:end + 400]:
    s = s[:end] + decl + s[end:]

# 修正错误码
s = s.replace('EPD_DRAW_FAILED;', 'EPD_DRAW_INVALID_CROP;')

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('ok:', 'pn_device_phase_engine_enabled' in io.open(P, encoding='utf-8').read())
