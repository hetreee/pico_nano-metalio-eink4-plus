"""library_scan.py — 扫描书目录，挑第一本能打开的书"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "scan_and_open" in s:
    print("already patched")
    raise SystemExit

start = s.index("static int open_reader(void) {")
end = s.index("\n}\n", start) + 3

new = '''/* 扫描书目录，依次尝试打开；返回第一本成功的。 */
static bool is_epub(const char *name) {
    const size_t n = strlen(name);
    return n > 5 && strcasecmp(name + n - 5, ".epub") == 0;
}

static int try_open(const char *path) {
    const bool epub = is_epub(path);

    if (epub && s_epub) { pn_epub_app_close(s_epub); s_epub = NULL; }
    if (!epub && s_txt) { pn_reader_app_close(s_txt); s_txt = NULL; }

    pn_status_t st;
    if (epub) {
        s_epub = heap_caps_calloc(1, sizeof(*s_epub), MALLOC_CAP_SPIRAM);
        if (!s_epub) return -1;
        st = pn_epub_app_open(s_epub, &s_pool, path, FONT_PATH, STATE_DIR, 28, now_ms());
    } else {
        s_txt = heap_caps_calloc(1, sizeof(*s_txt), MALLOC_CAP_SPIRAM);
        if (!s_txt) return -1;
        st = pn_reader_app_open(s_txt, &s_pool, path, FONT_PATH, STATE_DIR, 28, now_ms());
    }
    ESP_LOGI(TAG, "open st=%d type=%s %s", (int)st, epub ? "epub" : "txt", path);
    if (st != PN_OK) return -1;

    s_is_epub = epub;
    return 0;
}

static int open_reader(void) {
    (void)mkdir(STATE_DIR, 0777);

    DIR *dir = opendir(BOOK_DIR);
    if (dir) {
        struct dirent *ent;
        int tried = 0;
        while ((ent = readdir(dir)) != NULL && tried < 8) {
            if (ent->d_name[0] == '.' || !is_epub(ent->d_name)) continue;
            char path[320];
            snprintf(path, sizeof path, "%s/%s", BOOK_DIR, ent->d_name);
            tried++;
            if (try_open(path) == 0) { closedir(dir); return 0; }
        }
        closedir(dir);
        ESP_LOGW(TAG, "no epub opened, tried=%d", tried);
    } else {
        ESP_LOGW(TAG, "book dir unavailable: %s", BOOK_DIR);
    }

    /* 兜底：写一个测试 TXT 并打开，保证设备始终可用 */
    FILE *tf = fopen(BOOK_PATH, "w");
    if (tf) {
        for (int i = 0; i < 200; i++) {
            fprintf(tf, "Paragraph %d: the quick brown fox jumps over the lazy dog.\\n", i);
        }
        fclose(tf);
    }
    return try_open(BOOK_PATH);
}
'''
s = s[:start] + new + s[end:]

# 常量补充
if "#define BOOK_DIR" not in s:
    s = s.replace('#define BOOK_PATH  "/sdcard/pn_test.txt"',
                  '#define BOOK_PATH  "/sdcard/pn_test.txt"\n#define BOOK_DIR   "/sdcard/PinkOS/books"', 1)

# strings.h for strcasecmp
if "#include <strings.h>" not in s:
    s = s.replace('#include <sys/stat.h>', '#include <sys/stat.h>\n#include <strings.h>', 1)

open(P, "w", encoding="utf-8").write(s)
print("library scan wired")
