"""m3_styles.py — M3：CRISP(完整 GL16) 与 FAST(DU) 两种翻页风格的实测"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "M3 CRISP" in s:
    print("already patched")
    raise SystemExit

# 整屏填充助手
anchor = "void app_main(void) {"
helper = r"""/* 整屏填充单一灰阶（0=黑，15=白） */
static void fill_level(uint8_t *fb, unsigned level) {
    const uint8_t byte = (uint8_t)((level & 0x0F) | ((level & 0x0F) << 4));
    memset(fb, byte, (size_t)FB_STRIDE * PANEL_H);
}

"""
assert anchor in s
s = s.replace(anchor, helper + anchor, 1)

# 在 M2 测试之后插入 M3
tail_anchor = """    for (;;) {
        ESP_LOGI(TAG, "alive heap=%u", (unsigned)esp_get_free_heap_size());"""
m3 = r"""    /* M3：两种翻页风格的整页刷新耗时 */
    ESP_LOGI(TAG, "=== M3 CRISP (GL16 full 48 phases) ===");
    fill_level(fb, 0);
    epd_poweron();
    t0 = now_ms();
    enum EpdDrawError e3 = epd_hl_update_screen(hl, MODE_GL16, 25);
    uint32_t d3 = now_ms() - t0;
    epd_poweroff();
    ESP_LOGI(TAG, "CRISP err=%d %ums", (int)e3, (unsigned)d3);

    ESP_LOGI(TAG, "=== M3 FAST (DU binary) ===");
    draw_ramp16(fb);
    epd_poweron();
    t0 = now_ms();
    e3 = epd_hl_update_screen(hl, MODE_DU, 25);
    d3 = now_ms() - t0;
    epd_poweroff();
    ESP_LOGI(TAG, "FAST err=%d %ums", (int)e3, (unsigned)d3);

""" + tail_anchor
assert tail_anchor in s
s = s.replace(tail_anchor, m3, 1)

open(P, "w", encoding="utf-8").write(s)
print("M3 style test added")
