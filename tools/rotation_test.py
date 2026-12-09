"""rotation_test.py — 旋转验证：pn_frame 三标记 → pn_scan → 面板"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "ROTATION_TEST" in s:
    print("already patched")
    raise SystemExit

s = s.replace('#include "output_lcd/lcd_driver.h"',
              '#include "output_lcd/lcd_driver.h"\n#include "pn_frame.h"\n#include "pn_scan.h"', 1)

test = r'''
/* -------------------------------------------------- 旋转验证（一次性）
 * 逻辑帧上画三个标记：左上(0,0) 与 右上(604,0) 与 左下(0,1136)。
 * 上屏后据此判断旋转/镜像是否与预期一致，然后进入空闲。
 */
#define ROTATION_TEST 1

static void rotation_test(EpdiyHighlevelState *hl) {
    const size_t bytes = (size_t)(PN_SCAN_LOGICAL_W / 2) * PN_SCAN_LOGICAL_H;
    uint8_t *buf = heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
    if (!buf) { ESP_LOGE(TAG, "rotation test: no buffer"); return; }

    pn_frame_t f;
    if (!pn_frame_bind(&f, buf, bytes, PN_SCAN_LOGICAL_W, PN_SCAN_LOGICAL_H)) {
        ESP_LOGE(TAG, "rotation test: bind failed");
        heap_caps_free(buf);
        return;
    }
    pn_frame_clear(&f, 15);
    pn_frame_rect(&f, 0, 0, 80, 80, 0);                      /* 左上 */
    pn_frame_rect(&f, PN_SCAN_LOGICAL_W - 80, 0, 80, 80, 0); /* 右上 */
    pn_frame_rect(&f, 0, PN_SCAN_LOGICAL_H - 80, 80, 80, 0); /* 左下 */

    if (pn_scan_init() != 0) { ESP_LOGE(TAG, "rotation test: scan init failed"); heap_caps_free(buf); return; }
    if (pn_scan_commit(&f) != 0) ESP_LOGE(TAG, "rotation test: commit failed");
    if (pn_scan_refresh(PN_REFRESH_GC16) != 0) ESP_LOGE(TAG, "rotation test: refresh failed");
    ESP_LOGI(TAG, "rotation test done (3 markers on screen)");
    heap_caps_free(buf);
}
'''

anchor = "/* ------------------------------------------------------------- 主流程 */"
assert anchor in s
s = s.replace(anchor, test + "\n" + anchor, 1)

# 在 panel ready 之后调用，然后停机
call_anchor = '    ESP_LOGI(TAG, "white push: %s", install_white_push(hl) ? "on" : "off");'
assert call_anchor in s
s = s.replace(call_anchor, call_anchor + r'''

#if ROTATION_TEST
    epd_poweron();
    rotation_test(hl);
    epd_poweroff();
    for (;;) {
        ESP_LOGI(TAG, "rotation test idle heap=%u", (unsigned)esp_get_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
#endif''', 1)

open(P, "w", encoding="utf-8").write(s)
print("rotation test added")
