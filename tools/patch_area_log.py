import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

i = s.find('enum EpdDrawError epd_hl_update_area(EpdiyHighlevelState* state')
if i < 0:
    raise SystemExit('update_area not found')

# 找该函数内第一处 "return err;"
j = s.find('return err;', i)
if j < 0:
    raise SystemExit('return err not found')

log = 'ESP_LOGW("AREAERR", "err=%d", (int)err);\n    '
if 'AREAERR' not in s[j - 200:j]:
    s = s[:j] + log + s[j:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('area error log added')
else:
    print('already')
