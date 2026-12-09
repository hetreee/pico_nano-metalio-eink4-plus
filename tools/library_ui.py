"""library_ui.py — 书架第一步：列出书目录，条带可选，点击打开"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "lib_scan" in s:
    print("already patched")
    raise SystemExit

# ---- 1) 书架模块插在 on_touch 之后 ----
anchor = "/* ---------------------------------------------- M4：present 回调"
module = r'''/* ---------------------------------------------------------------- 书架
 * 第一步：把书目录列成条带，点击条带即打开对应书籍。
 * 文字标题留待字体渲染接入后再画。
 */
#define LIB_MAX_BOOKS 6
#define LIB_BAND_TOP  120
#define LIB_BAND_H    150
#define LIB_BAND_GAP  30

typedef struct {
    char path[288];
    int  y0;
    int  y1;
} lib_entry_t;

static lib_entry_t s_lib[LIB_MAX_BOOKS];
static int         s_lib_count;
static pn_display_t *s_display_lib;

/* 扫描书目录，收集可打开的条目 */
static int lib_scan(void) {
    s_lib_count = 0;
    DIR *dir = opendir(BOOK_DIR);
    if (!dir) return 0;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && s_lib_count < LIB_MAX_BOOKS) {
        if (ent->d_name[0] == '.') continue;
        const bool epub = is_epub(ent->d_name);
        const bool txt = strcasecmp(ent->d_name + strlen(ent->d_name) - 4, ".txt") == 0;
        if (!epub && !txt) continue;

        lib_entry_t *e = &s_lib[s_lib_count];
        snprintf(e->path, sizeof e->path, "%s/%s", BOOK_DIR, ent->d_name);
        e->y0 = LIB_BAND_TOP + s_lib_count * (LIB_BAND_H + LIB_BAND_GAP);
        e->y1 = e->y0 + LIB_BAND_H;
        s_lib_count++;
    }
    closedir(dir);
    return s_lib_count;
}

/* 画书架：白底 + 若干灰条带，条带内左侧加一个黑色序号块 */
static void lib_render(pn_frame_t *frame) {
    pn_frame_clear(frame, 15);
    for (int i = 0; i < s_lib_count; i++) {
        const lib_entry_t *e = &s_lib[i];
        pn_frame_rect(frame, 40, e->y0, PN_SCAN_LOGICAL_W - 80, e->y1 - e->y0, 7);
        pn_frame_rect(frame, 60, e->y0 + 40, 30 + i * 40, 70, 0);
    }
}

/* 命中测试：返回书序号，未命中返回 -1 */
static int lib_hit(int y) {
    for (int i = 0; i < s_lib_count; i++) {
        if (y >= s_lib[i].y0 && y < s_lib[i].y1) return i;
    }
    return -1;
}

'''
assert anchor in s
s = s.replace(anchor, module + anchor, 1)

open(P, "w", encoding="utf-8").write(s)
print("library module added (scan/render/hit)")
