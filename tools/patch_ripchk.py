import io
import re

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 在 ripple 提交处（select 成功之后）打印 carrier_wave 的相数
anchor = 'bool pn_device_ripple_select(int mode,pn_ripple_build_fn *build,pn_ripple_lookup_fn *lookup){'
if 'RIPCHK' not in s:
    s = s.replace(anchor,
                  'static void rip_chk(const char *where);\n' + anchor, 1)
    # 在 select 末尾（成功分支）加调用
    s = s.replace('    *build=ripple_build;*lookup=ripple_lookup;',
                  '    rip_chk("select");\n    *build=ripple_build;*lookup=ripple_lookup;', 1)
    # 定义函数（放在 select 之前）
    impl = ('static void rip_chk(const char *where) {\n'
            '    ESP_LOGW("RIPCHK", "%s carrier.phases=%d wave.phases=%d src.phases=%d flat=%d push=%d",\n'
            '             where, (int)carrier.phases, (int)carrier_wave.num_modes,\n'
            '             active.source ? (int)active.source->phases : -1,\n'
            '             (int)active.flat, (int)active.white_push);\n'
            '}\n')
    s = s.replace('static void rip_chk(const char *where);\n', impl, 1)
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('RIPCHK added:', 'RIPCHK' in io.open(P, encoding='utf-8').read())
