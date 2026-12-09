import io
import re

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()


def drop_function(text, header):
    i = text.find(header)
    if i < 0:
        return text
    # 回溯到行首
    start = text.rfind('\n', 0, i) + 1
    brace = text.find('{', i)
    depth = 0
    k = brace
    while k < len(text):
        if text[k] == '{':
            depth += 1
        elif text[k] == '}':
            depth -= 1
            if depth == 0:
                break
        k += 1
    end = k + 1
    end = text.find('\n', end) + 1
    return text[:start] + text[end:]


for hdr in ('static void ild_task(void *arg)',
            'static void rip_stat_task(void *arg)'):
    s = drop_function(s, hdr)

# 删除创建调用
s = re.sub(r'[ \t]*xTaskCreate\(ild_task[^\n]*\n', '', s)
s = re.sub(r'[ \t]*xTaskCreate\(rip_stat_task[^\n]*\n', '', s)

# 删除 ILDBG / RIPSTAT 残留行
lines = [ln for ln in s.split('\n')
         if '"ILDBG"' not in ln and '"RIPSTAT"' not in ln]
s = '\n'.join(lines)

# 删除 wipe 计数（仅用于日志）
s = s.replace('unsigned g_wipe_ok, g_wipe_fallback;\n', '')
s = s.replace('            g_wipe_ok++;\n', '')
s = s.replace('            g_wipe_fallback++;\n', '')
s = re.sub(r'[ \t]*extern unsigned g_wipe_ok, g_wipe_fallback;\n', '', s)
s = re.sub(r'[ \t]*extern unsigned g_ild[^;]*;\n', '', s)

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('remains:', any(t in s for t in ('ILDBG', 'RIPSTAT', 'ild_task', 'rip_stat_task', 'g_wipe_ok')))
