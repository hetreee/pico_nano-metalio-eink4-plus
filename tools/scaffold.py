"""scaffold_pn_port.py — M0：建立干净工程 D:\\deepseek\\pn_port

结构（见 docs/FRAMEWORK.md §7）：
  pn_port/
  ├── CMakeLists.txt / sdkconfig.defaults
  ├── components/pn_epd/    ← CloudZao epdiy + 板级（原样保留 include 结构）
  ├── components/pn_edc/    ← 压缩包资产（波形表/灰阶/策略/翻页/板级适配）
  └── main/                 ← M1 行为：身份日志 + CRC + 清屏 + 16 级灰阶
"""
import os
import shutil

SRC_EPDIY = r"D:\deepseek\build\m1\components\epdiy_port"
SRC_EDC = r"D:\deepseek\port"
DST = r"D:\deepseek\pn_port"

def ensure(p):
    os.makedirs(p, exist_ok=True)
    return p

# ---------- 目录 ----------
for d in ("components/pn_epd", "components/pn_edc", "main", "tools", "docs"):
    ensure(os.path.join(DST, d))

# ---------- pn_epd：复用已验证的 epdiy 组件 ----------
epd_dst = os.path.join(DST, "components", "pn_epd")
if os.path.isdir(os.path.join(epd_dst, "root")):
    shutil.rmtree(os.path.join(epd_dst, "root"))
shutil.copytree(os.path.join(SRC_EPDIY, "root"), os.path.join(epd_dst, "root"))
print("copied pn_epd/root")

# ---------- pn_edc：压缩包资产 ----------
edc_dst = os.path.join(DST, "components", "pn_edc")
for sub in ("wave", "display", "refresh", "turn", "board"):
    src = os.path.join(SRC_EDC, sub)
    dst = os.path.join(edc_dst, sub)
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
print("copied pn_edc/*")

print("scaffold done ->", DST)
