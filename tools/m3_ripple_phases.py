"""m3_ripple_phases.py — RIPPLE 改为一次刷新内 3 段数据（20 相）"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "rip_cb" in s:
    print("already patched")
    raise SystemExit

helper = r'''/* RIPPLE 逐相钩子：20 相分 3 段（0-6 拍1，7-13 拍2，14-19 拍3），每段换一档数据 */
#define RIP_PHASES 20
#define RIP_SEG    7
#define RIP_TAPS   3

static const uint8_t *s_rip_diff[RIP_TAPS];

static const uint8_t *rip_cb(void *user, int phase) {
    (void)user;
    if (phase < 0 || phase >= RIP_PHASES) return NULL;
    const int tap = phase < RIP_SEG ? 0 : (phase < 2 * RIP_SEG ? 1 : 2);
    return s_rip_diff[tap];
}

'''
anchor = "void app_main(void) {"
assert anchor in s
s = s.replace(anchor, helper + anchor, 1)

# 替换旧的三次整页刷新为逐相版本
start = s.index("    /* M3 RIPPLE：压缩包三拍混合，每拍 FAST(DU) 呈现 */")
end = s.index("    for (;;) {\n        ESP_LOGI(TAG, \"alive heap=%u\"")
new = r'''    /* M3 RIPPLE：一次刷新内分 3 段数据（压缩包三拍），20 相完成 */
    ESP_LOGI(TAG, "=== M3 RIPPLE (3 taps inside one refresh, %d phases) ===", RIP_PHASES);
    {
        static const int kTapPctNew[RIP_TAPS] = { 60, 20, 100 };
        const size_t fb_bytes = (size_t)FB_STRIDE * PANEL_H;
        uint8_t *old_fb = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM);
        uint8_t *new_fb = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM);
        uint8_t *scratch = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM);

        bool ok = old_fb && new_fb && scratch;
        for (int i = 0; ok && i < RIP_TAPS; i++) {
            s_rip_diff[i] = heap_caps_aligned_alloc(64, 2 * fb_bytes, MALLOC_CAP_SPIRAM);
            if (!s_rip_diff[i]) ok = false;
        }

        if (ok) {
            memset(old_fb, 0x00, fb_bytes);   /* 旧页：全黑 */
            draw_ramp16(new_fb);              /* 新页 */
            memcpy(scratch, old_fb, fb_bytes);

            for (int i = 0; i < RIP_TAPS; i++) {
                blend_frames(scratch, old_fb, new_fb, kTapPctNew[i]);
                EpdRect full = epd_full_screen();
                epd_difference_image_cropped(scratch, hl->back_fb, full, (uint8_t *)s_rip_diff[i],
                                             hl->dirty_lines, hl->dirty_columns);
            }

            const uint32_t t0r = now_ms();
            epd_poweron();
            const enum EpdDrawError er = epd_hl_animate_hook(hl, rip_cb, NULL, RIP_PHASES, MODE_DU, 25);
            epd_poweroff();
            ESP_LOGI(TAG, "RIPPLE err=%d total=%ums", (int)er, (unsigned)(now_ms() - t0r));
            memcpy(hl->front_fb, new_fb, fb_bytes);
            memcpy(hl->back_fb, new_fb, fb_bytes);
        }
        heap_caps_free(old_fb);
        heap_caps_free(new_fb);
        heap_caps_free(scratch);
    }

'''
s = s[:start] + new + s[end:]
open(P, "w", encoding="utf-8").write(s)
print("ripple switched to phase-based")
