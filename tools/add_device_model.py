import io

# 1) pn_brand.h：新增设备型号字段（上游默认 PicoNano，我们的移植版填 Metalio）
B = r'D:\deepseek\pn_port\components\pn_core\include\pn_brand.h'
b = io.open(B, encoding='utf-8', errors='replace').read()
if 'PN_DEVICE_MODEL' not in b:
    anchor = '#define PN_PRODUCT_VERSION "1.2.7"'
    if anchor not in b:
        raise SystemExit('version line not found')
    b = b.replace(anchor, anchor + '\n'
                  '/// 设备型号：区分同一产品线的不同硬件（官方刷机页据此列出设备）\n'
                  '/// Device model: distinguishes hardware variants of the same product line.\n'
                  '#define PN_DEVICE_MODEL "Metalio-E-INK4-Plus-ESP32S31"', 1)
    io.open(B, 'w', encoding='utf-8', newline='\n').write(b)

# 2) 开机日志：型号 + 版本
A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()
if 'PN_DEVICE_MODEL' not in a:
    anchor2 = 'pn_device_power_init();'
    if anchor2 not in a:
        raise SystemExit('power init anchor missing')
    a = a.replace(anchor2,
                  anchor2 + '\n    ESP_LOGI(TAG, "build: %s %s (%s)", PN_BRAND_NAME, PN_PRODUCT_VERSION, PN_DEVICE_MODEL);',
                  1)
    if '#include "pn_brand.h"' not in a:
        # 加在最后一个 include 之后
        last = a.rfind('#include')
        end = a.find('\n', last) + 1
        a = a[:end] + '#include "pn_brand.h"\n' + a[end:]
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('brand:', 'PN_DEVICE_MODEL' in io.open(B, encoding='utf-8').read(),
      'app:', 'build: %s %s (%s)' in io.open(A, encoding='utf-8').read())
