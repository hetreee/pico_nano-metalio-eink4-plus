import io

# 1) 撤销 FORCE_NO_PIE 注入
P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()
s = s.replace('(enum EpdDrawMode)(ripple_mode | 0x800u)   /* MODE_FORCE_NO_PIE：走逐行查表，波纹/LUT 需要 */',
              '(enum EpdDrawMode)ripple_mode')
io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

# 2) 关闭 wrap
C = r'D:\deepseek\pn_port\components\pn_app\CMakeLists.txt'
c = io.open(C, encoding='utf-8').read()
lines = [ln for ln in c.split('\n')
         if 'wrap=find_lut_functions' not in ln and '白推观测' not in ln]
io.open(C, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines).rstrip() + '\n')

print('no_pie reverted:', 'MODE_FORCE_NO_PIE：走逐行查表' not in io.open(P, encoding='utf-8').read(),
      ' wrap off:', 'wrap=find_lut_functions' not in io.open(C, encoding='utf-8').read())
