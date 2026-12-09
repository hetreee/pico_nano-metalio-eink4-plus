"""fix_epub_dispatch.py — 按扩展名分派 EPUB/TXT 两个阅读器入口"""
import re

P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "s_is_epub" in s:
    print("already patched")
    raise SystemExit

# 1) 头文件
s = s.replace('#include "pn_reader_app.h"',
              '#include "pn_reader_app.h"\n#include "pn_epub_app.h"', 1)

# 2) 声明替换
old_decl = "static pn_reader_app_t *s_app;   /* 阅读器状态，PSRAM */"
assert old_decl in s
new_decl = """static pn_reader_app_t *s_txt;    /* 文本阅读器（PSRAM） */
static pn_epub_app_t   *s_epub;   /* EPUB 阅读器（PSRAM） */
static bool             s_is_epub;

/* 两个应用类型接口不同，这里做一层薄分派 */
static bool app_ready(void) { return s_is_epub ? (s_epub != NULL) : (s_txt != NULL); }

static pn_status_t app_step(pn_reader_action_t act, pn_display_t *display) {
    return s_is_epub
        ? pn_epub_app_step(s_epub, act, now_ms(), reader_present, display)
        : pn_reader_app_step(s_txt, act, now_ms(), reader_present, display);
}"""
s = s.replace(old_decl, new_decl, 1)

# 3) 重写 open_reader
start = s.index("static int open_reader(void) {")
end = s.index("\n}\n", start) + 3
new_open = '''static int open_reader(void) {
    (void)mkdir(STATE_DIR, 0777);

    /* 兜底文本：卡不可写时仍能验证链路 */
    FILE *tf = fopen(BOOK_PATH, "w");
    if (tf) {
        for (int i = 0; i < 200; i++) {
            fprintf(tf, "Paragraph %d: the quick brown fox jumps over the lazy dog.\\n", i);
        }
        fclose(tf);
    }

    /* 依次尝试：EPUB 走 pn_epub_app，文本走 pn_reader_app */
    static const char *kBooks[] = {
        "/sdcard/PinkOS/books/鬼吹灯全集(全八卷·无删改网络原版·读校本) (天下霸唱) (z-library.sk, 1lib.sk, z-lib.sk).epub",
        "/sdcard/PinkOS/books/【南派三叔】盗笔系列.epub",
        BOOK_PATH,
    };

    for (size_t i = 0; i < sizeof kBooks / sizeof kBooks[0]; i++) {
        const char *path = kBooks[i];
        const size_t n = strlen(path);
        const bool epub = n > 5 && strcasecmp(path + n - 5, ".epub") == 0;

        pn_status_t st;
        if (epub) {
            s_epub = heap_caps_calloc(1, sizeof(*s_epub), MALLOC_CAP_SPIRAM);
            if (!s_epub) continue;
            st = pn_epub_app_open(s_epub, &s_pool, path, FONT_PATH, STATE_DIR, 28, now_ms());
        } else {
            s_txt = heap_caps_calloc(1, sizeof(*s_txt), MALLOC_CAP_SPIRAM);
            if (!s_txt) continue;
            st = pn_reader_app_open(s_txt, &s_pool, path, FONT_PATH, STATE_DIR, 28, now_ms());
        }
        ESP_LOGI(TAG, "open st=%d type=%s book=%s", (int)st, epub ? "epub" : "txt", path);
        if (st == PN_OK) {
            s_is_epub = epub;
            return 0;
        }
    }
    return -1;
}
'''
s = s[:start] + new_open + s[end:]

# 4) 调用点替换
s = re.sub(r"pn_reader_app_step\(s_app,\s*(PN_APP_[A-Z]+),\s*now_ms\(\),\s*reader_present,\s*&display\)",
           r"app_step(\1, &display)", s)
s = s.replace("if (s_app) {", "if (app_ready()) {")

open(P, "w", encoding="utf-8").write(s)
print("epub dispatch wired")
