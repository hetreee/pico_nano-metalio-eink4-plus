import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'FBDUMP' not in s:
    anchor = 'bool reading_exit=profile==PN_REFRESH_EXIT_GC16;'
    k = s.find(anchor)
    if k < 0:
        raise SystemExit('anchor missing')
    add = ('''
    if (reading_exit) { /* FBDUMP：每侧只打 64 字节 */
        static bool dumped;
        if (!dumped) {
            dumped = true;
            const uint8_t *fb_b = hardware.hl.back_fb;
            const uint8_t *fb_f = hardware.hl.front_fb;
            if (fb_b && fb_f) {
                char a[3 * 32 + 1], b[3 * 32 + 1];
                for (int row = 0; row < 2; row++) {
                    for (int i = 0; i < 16; i++) {
                        int o = row * 16 + i;
                        sprintf(a + i * 3, "%02x ", fb_b[o]);
                        sprintf(b + i * 3, "%02x ", fb_f[o]);
                    }
                    ESP_LOGW("FBDUMP", "back[%d]=%s front[%d]=%s", row, a, row, b);
                }
            }
        }
    }
''')
    s = s.replace(anchor, anchor + add, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
    print('inserted')

print('ok:', 'FBDUMP' in io.open(P, encoding='utf-8').read())
