import io

# 1) highlevel.c：暴露调试指针（每次 update_area 更新）
H = r'D:\deepseek\pn_port\components\pn_epd\root\boards\common\display\epdiy\highlevel.c'
h = io.open(H, encoding='utf-8', errors='replace').read()

if 'g_dbg_back' not in h:
    i = h.find('#include')
    j = h.find('\n', i)
    h = h[:j + 1] + ('const uint8_t* g_dbg_back; const uint8_t* g_dbg_front; '
                     'const uint8_t* g_dbg_diff; int g_dbg_stride;\n') + h[j + 1:]

    # 在 diff_area 计算之后记录指针
    anchor = 'ILDBG'
    k = h.find('static bool s_dumped;')
    if k > 0:
        st = h.rfind('{', 0, k)
        h = h[:st] + ('{ g_dbg_back = state->back_fb; g_dbg_front = state->front_fb; '
                      'g_dbg_diff = state->difference_fb; g_dbg_stride = epd_width() / 2; }\n    ') + h[st:]
    io.open(H, 'w', encoding='utf-8', newline='\n').write(h)

# 2) app_main.c：ild_task 里打印真实帧对比
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()

start = a.find('            static uint8_t t_to[16]')
if start < 0:
    raise SystemExit('selftest block not found')
end = a.find('        }', start)

new = '''            extern const uint8_t* g_dbg_back; extern const uint8_t* g_dbg_front;
            extern const uint8_t* g_dbg_diff; extern int g_dbg_stride;
            if (g_dbg_back && g_dbg_diff) {
                uint8_t il[16]; uint8_t col[8] = {0};
                const size_t off = (size_t)200 * (size_t)g_dbg_stride;
                uint32_t d = interlace_4bpp_line_scalar(g_dbg_back + off, g_dbg_front + off, il, col, 16);
                const uint8_t* dm = g_dbg_diff + (size_t)200 * (size_t)epd_width();
                ESP_LOGI(TAG, "ILCMP d=%u il=%02x%02x%02x%02x mask=%02x%02x%02x%02x",
                         (unsigned)d, il[0], il[1], il[2], il[3], dm[0], dm[1], dm[2], dm[3]);
            }
'''
a = a[:start] + new + a[end:]
io.open(A, 'w', encoding='utf-8', newline='\n').write(a)
print('done')
