import io
import os
import re

TAGS = ('MODEDBG', 'HITDBG', 'EVTDBG', 'OPENDBG', 'DRAWBASE', 'AREAERR', 'HLDBG',
        'WAVECNT', 'EPUBDBG', 'INDBG', 'PN_PRESENT', 'TOUCHDBG', 'READDBG',
        'ASYNCDBG', 'RID')

ROOT = r'D:\deepseek\pn_port\components'

def strip_statements(text):
    """删除包含诊断标签的 C 语句（到分号或换行为止），保留其余代码。"""
    out = []
    for line in text.split('\n'):
        if any('"%s"' % t in line for t in TAGS):
            # 若该行除了日志外还有代码（如 if(...)ESP_LOGx(...);），仅删除日志片段
            m = re.search(r'ESP_LOG[WIE]\(\s*"[A-Z]+".*?\)\s*;', line)
            if m:
                line = line[:m.start()] + line[m.end():]
                if line.strip() in ('', '{}'):
                    continue
                out.append(line)
                continue
            continue
        out.append(line)
    return '\n'.join(out)

changed = []
for cur, _, fs in os.walk(ROOT):
    for f in fs:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(cur, f)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        if not any('"%s"' % tag in t for tag in TAGS):
            continue
        new = strip_statements(t)
        if new != t:
            io.open(p, 'w', encoding='utf-8', newline='\n').write(new)
            changed.append(os.path.relpath(p, ROOT))

print('cleaned:', changed)
