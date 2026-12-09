"""remove_stress.py — 删除压力测试循环，便于验证阅读进度"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "turn stress" not in s:
    print("already removed")
    raise SystemExit

start = s.index("        /* 连续翻页压力测试")
end = s.index("        /* 触摸：上滑下一页、下滑上一页 */")
s = s[:start] + s[end:]

open(P, "w", encoding="utf-8").write(s)
print("stress loop removed")
