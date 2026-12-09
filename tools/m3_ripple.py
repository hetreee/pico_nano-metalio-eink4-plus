"""m3_ripple.py — M3 RIPPLE：压缩包三拍混合（60/60 → 20/80 → 100/0）"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "M3 RIPPLE" in s:
    print("already patched")
    raise SystemExit

helper = r"""/* 4bpp 整帧混合：dst = (new*pct_new + old*(100-pct_new))/100 */
static void blend_frames(uint8_t *dst, const uint8_t *old_fb, const uint8_t *new_fb, int pct_new) {
    const int total = FB_STRIDE * PANEL_H;
    for (int i = 0; i < total; i++) {
        const unsigned o = old_fb[i], n = new_fb[i];
        unsigned out = 0;
        for (int half = 0; half < 2; half++) {
            const unsigned shift = half ? 4u : 0u;
            const unsigned ov = (o >> shift) & 0x0Fu;
            const unsigned nv = (n >> shift) & 0x0Fu;
            const unsigned v = (nv * (unsigned)pct_new + ov * (unsigned)(100 - pct_new)) / 100u;
            out |= (v & 0x0F) << shift;
        }
        dst[i] = (uint8_t)out;
    }
}

"""
anchor = "void app_main(void) {"
assert anchor in s
s = s.replace(anchor, helper + anchor, 1)

tail_anchor = """    for (;;) {
        ESP_LOGI(TAG, "alive heap=%u", (unsigned)esp_get_free_heap_size());"""
ripple = r"""    /* M3 RIPPLE：压缩包三拍混合，每拍 FAST(DU) 呈现 */
    ESP_LOGI(TAG, "=== M3 RIPPLE (3 taps: 60/60 -> 20/80 -> 100/0) ===");
    {
        static const int kTapPctNew[3] = { 60, 20, 100 };
        const size_t fb_bytes = (size_t)FB_STRIDE * PANEL_H;
        uint8_t *old_fb = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM);
        uint8_t *new_fb = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM);
        if (old_fb && new_fb) {
            memcpy(old_fb, fb, fb_bytes);          /* 旧页 */
            draw_ramp16(new_fb);                   /* 新页 */

            const uint32_t t_all = now_ms();
            epd_poweron();
            for (int tap = 0; tap < 3; tap++) {
                blend_frames(fb, old_fb, new_fb, kTapPctNew[tap]);
                const uint32_t t1 = now_ms();
                const enum EpdDrawError er = epd_hl_update_screen(hl, MODE_DU, 25);
                ESP_LOGI(TAG, "ripple tap%d pct=%d err=%d %ums",
                         tap + 1, kTapPctNew[tap], (int)er, (unsigned)(now_ms() - t1));
            }
            epd_poweroff();
            ESP_LOGI(TAG, "RIPPLE total=%ums", (unsigned)(now_ms() - t_all));
        }
        heap_caps_free(old_fb);
        heap_caps_free(new_fb);
    }

""" + tail_anchor
assert tail_anchor in s
s = s.replace(tail_anchor, ripple, 1)

open(P, "w", encoding="utf-8").write(s)
print("M3 RIPPLE added (PSRAM buffers)")
