"""last_book.py — 记住上次成功打开的书，加速开机"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "last_book" in s:
    print("already patched")
    raise SystemExit

old = '''static int open_reader(void) {
    (void)mkdir(STATE_DIR, 0777);
'''
new = '''#define LAST_BOOK_FILE STATE_DIR "/last_book.txt"

/* 记录/读取上次成功打开的书，避免每次开机重试坏书 */
static void remember_book(const char *path) {
    FILE *f = fopen(LAST_BOOK_FILE, "w");
    if (f) { fputs(path, f); fclose(f); }
}

static bool recall_book(char *out, size_t cap) {
    FILE *f = fopen(LAST_BOOK_FILE, "r");
    if (!f) return false;
    const bool ok = fgets(out, (int)cap, f) != NULL;
    fclose(f);
    if (!ok) return false;
    out[strcspn(out, "\\r\\n")] = 0;
    return out[0] != 0;
}

static int open_reader(void) {
    (void)mkdir(STATE_DIR, 0777);

    /* 快路径：上次读的那本直接打开 */
    char last[320];
    if (recall_book(last, sizeof last)) {
        ESP_LOGI(TAG, "recall %s", last);
        if (try_open(last) == 0) return 0;
    }
'''
assert old in s
s = s.replace(old, new, 1)

old2 = '''            tried++;
            if (try_open(path) == 0) { closedir(dir); return 0; }'''
new2 = '''            tried++;
            if (try_open(path) == 0) { remember_book(path); closedir(dir); return 0; }'''
assert old2 in s
s = s.replace(old2, new2, 1)

open(P, "w", encoding="utf-8").write(s)
print("last-book cache wired")
