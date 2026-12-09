"""library_wire.py — 把书架接进触摸流程：轻点开书架，点条带开书"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "lib_show" in s:
    print("already patched")
    raise SystemExit

# ---- 1) 书架操作函数（放在 lib_hit 之后）----
anchor = "/* ---------------------------------------------- M4：present 回调"
ops = r'''/* 书架显示与选择：复用 present 链路直接上屏 */
static pn_frame_t s_lib_frame;
static uint8_t   *s_lib_pixels;
static bool       s_in_lib;

static int lib_show(pn_display_t *display) {
    if (!s_lib_pixels) {
        s_lib_pixels = heap_caps_aligned_alloc(64, FB_BYTES, MALLOC_CAP_SPIRAM);
        if (!s_lib_pixels) return -1;
        if (!pn_frame_bind(&s_lib_frame, s_lib_pixels, FB_BYTES,
                           PN_SCAN_LOGICAL_W, PN_SCAN_LOGICAL_H)) return -1;
    }
    if (lib_scan() <= 0) return -1;

    lib_render(&s_lib_frame);
    reader_present(display, &s_lib_frame, PN_REFRESH_GC16);
    s_in_lib = true;
    ESP_LOGI(TAG, "library shown n=%d", s_lib_count);
    return 0;
}

static int lib_open_at(pn_display_t *display, int y) {
    const int idx = lib_hit(y);
    if (idx < 0) return -1;

    s_in_lib = false;
    ESP_LOGI(TAG, "library select %d %s", idx, s_lib[idx].path);
    if (try_open(s_lib[idx].path) != 0) return -1;
    remember_book(s_lib[idx].path);
    return app_step(PN_APP_OPEN, display) == PN_OK ? 0 : -1;
}

'''
assert anchor in s
s = s.replace(anchor, ops + anchor, 1)

# ---- 2) 触摸：轻点 = 开书架 / 选书；滑动 = 翻页 ----
old = '''                    const int dy = s_ty1 - s_ty0;
                    const int dx = s_tx1 - s_tx0;
                    /* 只认纵向手势：纵向位移足够，且明显大于横向 */
                    const bool vertical = (dy < 0 ? -dy : dy) > 40 &&
                                          (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx) * 2;
                    if (vertical) {'''
new = '''                    const int dy = s_ty1 - s_ty0;
                    const int dx = s_tx1 - s_tx0;
                    const int ady = dy < 0 ? -dy : dy;
                    const int adx = dx < 0 ? -dx : dx;

                    /* 轻点（几乎无位移）：书架模式下选书，阅读模式下打开书架 */
                    if (ady <= 20 && adx <= 20) {
                        if (s_in_lib) {
                            (void)lib_open_at(&display, s_ty1);
                        } else {
                            (void)lib_show(&display);
                        }
                        continue;
                    }

                    if (s_in_lib) continue;   /* 书架中忽略滑动 */

                    /* 只认纵向手势：纵向位移足够，且明显大于横向 */
                    const bool vertical = ady > 40 && ady > adx * 2;
                    if (vertical) {'''
assert old in s
s = s.replace(old, new, 1)

open(P, "w", encoding="utf-8").write(s)
print("library wired into touch flow")
