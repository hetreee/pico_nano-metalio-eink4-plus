"""review1_pn_scan.py — 复审①修正：钩子回调、stride 校验、状态同步、缺头文件"""
P = r"D:\deepseek\pn_port\components\pn_scan\pn_scan.c"
s = open(P, encoding="utf-8").read()

# 1) 缺 FreeRTOS 头（vTaskDelay）
s = s.replace('#include "esp_heap_caps.h"',
              '#include "freertos/FreeRTOS.h"\n#include "freertos/task.h"\n#include "esp_heap_caps.h"', 1)

# 2) RIPPLE 需要逐相回调；原先传 NULL 等于不换数据
hook = '''
/* RIPPLE 逐相回调：20 相分 3 段（0-6/7-13/14-19） */
static const uint8_t *rip_hook(void *user, int phase) {
    (void)user;
    if (phase < 0 || phase >= RIP_PHASES) return NULL;
    const int tap = phase < RIP_SEG ? 0 : (phase < 2 * RIP_SEG ? 1 : 2);
    return s_rip_diff[tap];
}
'''
s = s.replace("/* ------------------------------------------------------------- 档位映射 */",
              hook + "\n/* ------------------------------------------------------------- 档位映射 */", 1)

# 3) 使用回调 + 动画后同步 front/back
s = s.replace('const enum EpdDrawError e = epd_hl_animate_hook(s_hl, NULL, NULL, RIP_PHASES, MODE_DU, 25);',
              'const enum EpdDrawError e = epd_hl_animate_hook(s_hl, rip_hook, NULL, RIP_PHASES, MODE_DU, 25);')
s = s.replace('    heap_caps_free(tmp);\n    (void)profile;\n    return e == EPD_DRAW_SUCCESS ? 0 : -1;',
              '    heap_caps_free(tmp);\n    (void)profile;\n'
              '    if (e == EPD_DRAW_SUCCESS) {                 /* 同步内部状态，避免下次差分起点错误 */\n'
              '        memcpy(s_hl->front_fb, s_fb, FB_BYTES);\n'
              '        memcpy(s_hl->back_fb, s_fb, FB_BYTES);\n'
              '    }\n'
              '    return e == EPD_DRAW_SUCCESS ? 0 : -1;')

# 4) stride 校验（防止越界读）
s = s.replace('    if (frame->width != PN_SCAN_LOGICAL_W || frame->height != PN_SCAN_LOGICAL_H) return -1;',
              '    if (frame->width != PN_SCAN_LOGICAL_W || frame->height != PN_SCAN_LOGICAL_H) return -1;\n'
              '    if (frame->stride < (size_t)(PN_SCAN_LOGICAL_W / 2)) return -1;')

open(P, "w", encoding="utf-8").write(s)
print("review1 fixes applied: 4")
