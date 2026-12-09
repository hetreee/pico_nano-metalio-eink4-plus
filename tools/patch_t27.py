import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

start = s.find('    if (reading_exit) { /* FBDUMP')
if start < 0:
    start = s.find('    if (reading_exit) {')
if start < 0:
    raise SystemExit('block not found')

# 找到该块的结尾（花括号匹配，从 start 处的 { 起）
b = s.find('{', start)
depth = 0
i = b
while i < len(s):
    if s[i] == '{':
        depth += 1
    elif s[i] == '}':
        depth -= 1
        if depth == 0:
            break
    i += 1
end = i + 1

block = '''    if (reading_exit) { /* FBDIFF: whole-frame difference counter */
        if (hardware.hl.back_fb && hardware.hl.front_fb) {
            const size_t n = (size_t)(epd_width() / 2) * (size_t)epd_height();
            size_t diff = 0;
            for (size_t k = 0; k < n; k++)
                if (hardware.hl.back_fb[k] != hardware.hl.front_fb[k]) diff++;
            ESP_LOGW("FBDIFF", "n=%u diff=%u known=%d",
                     (unsigned)n, (unsigned)diff, (int)panel_known);
        }
    }'''

s = s[:start] + block + s[end:]
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('ok:', 'FBDIFF' in io.open(P, encoding='utf-8').read())
