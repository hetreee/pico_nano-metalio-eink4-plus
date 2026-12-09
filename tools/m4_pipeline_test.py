"""m4_pipeline_test.py — M4-2 步骤1-2：pn_display 调度 + pn_scan 扫描闭环"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "M4 pipeline" in s:
    print("already patched")
    raise SystemExit

test = r'''
/* -------------------------------------------------- M4：调度器 + 扫描闭环
 * 1) 绑定 2 块逻辑帧 → pn_display_init
 * 2) begin_draw → 画标记 → publish(GC16)
 * 3) start job → pn_scan_commit/refresh → complete
 * 用于验证 pico_nano 的缓冲调度与我们扫描器的接口闭环。
 */
static void m4_pipeline_test(void) {
    enum { FRAME_COUNT = 2 };
    pn_frame_t frames[FRAME_COUNT];
    uint8_t *bufs[FRAME_COUNT] = { 0 };
    const size_t bytes = (size_t)(PN_SCAN_LOGICAL_W / 2) * PN_SCAN_LOGICAL_H;

    for (int i = 0; i < FRAME_COUNT; i++) {
        bufs[i] = heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
        if (!bufs[i] || !pn_frame_bind(&frames[i], bufs[i], bytes, PN_SCAN_LOGICAL_W, PN_SCAN_LOGICAL_H)) {
            ESP_LOGE(TAG, "M4 pipeline: frame %d alloc/bind failed", i);
            return;
        }
    }

    pn_display_t display;
    if (pn_display_init(&display, frames, FRAME_COUNT, 1) != PN_OK) {
        ESP_LOGE(TAG, "M4 pipeline: display init failed");
        return;
    }
    ESP_LOGI(TAG, "M4 pipeline: display init ok, buffers=%d", FRAME_COUNT);

    pn_draw_lease_t lease;
    pn_frame_t *frame = NULL;
    if (pn_display_begin_draw(&display, 1, &lease, &frame) != PN_OK || !frame) {
        ESP_LOGE(TAG, "M4 pipeline: begin_draw failed");
        return;
    }
    pn_frame_clear(frame, 15);
    pn_frame_rect(frame, 0, 0, 80, 80, 0);
    pn_frame_rect(frame, PN_SCAN_LOGICAL_W - 80, 0, 80, 80, 0);
    pn_frame_rect(frame, 0, PN_SCAN_LOGICAL_H - 80, 80, 80, 0);

    if (pn_display_publish(&display, &lease, 1, PN_REFRESH_GC16) != PN_OK) {
        ESP_LOGE(TAG, "M4 pipeline: publish failed");
        return;
    }

    pn_display_job_t job;
    if (pn_display_start(&display, &job) != PN_OK) {
        ESP_LOGE(TAG, "M4 pipeline: start failed");
        return;
    }
    const uint32_t t0 = now_ms();
    const bool ok = (pn_scan_commit(job.frame) == 0) && (pn_scan_refresh(job.profile) == 0);
    pn_display_complete(&display, &job, ok);
    ESP_LOGI(TAG, "M4 pipeline: job page=%llu profile=%d %s %ums",
             (unsigned long long)job.page_id, (int)job.profile, ok ? "ok" : "FAILED",
             (unsigned)(now_ms() - t0));
}
'''

anchor = "/* -------------------------------------------------- 旋转验证（一次性）"
assert anchor in s
s = s.replace(anchor, test + "\n" + anchor, 1)

# 在旋转测试之后调用流水线测试，然后停机
call_anchor = """#if ROTATION_TEST
    epd_poweron();
    rotation_test(hl);
    epd_poweroff();"""
new_call = """#if ROTATION_TEST
    epd_poweron();
    rotation_test(hl);
    m4_pipeline_test();
    epd_poweroff();"""
assert call_anchor in s
s = s.replace(call_anchor, new_call, 1)

open(P, "w", encoding="utf-8").write(s)
print("M4 pipeline test added")
