import io

P = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

def wrap(sig, name, body_ret):
    """在函数体第一行插入日志；不改返回值。"""
    i = s.find(sig)
    if i < 0:
        return s, False
    brace = s.find('{', i)
    log = '\n    ESP_LOGW("HLDBG", "%s mode=0x%%X", (unsigned)mode);' % name
    return s[:brace + 1] + log + s[brace + 1:], True

pairs = [
    ('enum EpdDrawError epd_hl_update_screen(EpdiyHighlevelState* state', 'screen'),
    ('enum EpdDrawError epd_hl_update_screen_full(', 'full'),
    ('enum EpdDrawError epd_hl_update_screen_from_white(', 'from_white'),
    ('enum EpdDrawError epd_hl_update_area_full(', 'area_full'),
]
n = 0
for sig, name in pairs:
    s, ok = wrap(sig, name, None)
    if ok:
        n += 1

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('wrapped', n)
