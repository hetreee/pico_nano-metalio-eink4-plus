import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'SHELFB' not in s:
    anchor = '    static uint32_t s_frame_hash;'
    k = s.find(anchor)
    if k < 0:
        raise SystemExit('anchor missing')
    probe = '''    if (profile == PN_REFRESH_EXIT_GC16 && frame && frame->pixels) {
        const size_t fn = (size_t)frame->stride * (size_t)frame->height;
        size_t nonwhite = 0;
        for (size_t k2 = 0; k2 < fn; k2++)
            if (frame->pixels[k2] != 0xFF) nonwhite++;
        ESP_LOGW("SHELFB", "nonwhite=%u/%u stride=%d h=%d",
                 (unsigned)nonwhite, (unsigned)fn, (int)frame->stride, (int)frame->height);
    }
'''
    s = s[:k] + probe + s[k:]
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'SHELFB' in io.open(P, encoding='utf-8').read())
