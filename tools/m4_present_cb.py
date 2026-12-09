"""m4_present_cb.py — 实现 pn_reader_present_fn 回调并验证"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "reader_present" in s:
    print("already patched")
    raise SystemExit

cb = r'''
/* ---------------------------------------------- M4：present 回调
 * 阅读器把渲染好的帧交给我们：取空帧 → 拷贝 → 发布 → 立即消费一次 job。
 * ctx 必须是 pn_display_t*；token 由 init 时固定，这里用静态保存。
 */
static pn_display_t *s_display;
static pn_job_token_t s_token = { .session = 1, .generation = 1 };
static uint64_t s_page_id;

static pn_status_t reader_present(void *ctx, const pn_frame_t *frame, pn_refresh_t profile) {
    pn_display_t *display = (pn_display_t *)ctx;
    if (!display || !frame || !frame->pixels) return PN_OK;

    pn_draw_lease_t lease;
    pn_frame_t *dst = NULL;
    if (pn_display_begin_draw(display, s_token, &lease, &dst) != PN_OK || !dst) return PN_OK;

    const size_t row_bytes = (size_t)(PN_SCAN_LOGICAL_W / 2);
    for (int y = 0; y < dst->height; y++) {
        memcpy(dst->pixels + (size_t)y * dst->stride, frame->pixels + (size_t)y * frame->stride, row_bytes);
    }
    if (pn_display_publish(display, &lease, ++s_page_id, profile) != PN_OK) return PN_OK;

    pn_display_job_t job;
    if (pn_display_start(display, &job) != PN_OK) return PN_OK;
    const bool ok = (pn_scan_commit(job.frame) == 0) && (pn_scan_refresh(job.profile) == 0);
    pn_display_complete(display, &job, ok);
    ESP_LOGI(TAG, "present: page=%llu profile=%d %s", (unsigned long long)job.page_id,
             (int)job.profile, ok ? "ok" : "FAILED");
    return PN_OK;
}
'''

anchor = "/* -------------------------------------------------- M4：调度器 + 扫描闭环"
assert anchor in s
s = s.replace(anchor, cb + "\n" + anchor, 1)

# 在流水线测试末尾调用一次 present 回调做验证
call_anchor = """    ESP_LOGI(TAG, "M4 pipeline: job page=%llu profile=%d %s %ums",
             (unsigned long long)job.page_id, (int)job.profile, ok ? "ok" : "FAILED",
             (unsigned)(now_ms() - t0));"""
new_call = call_anchor + r'''

    /* 验证 present 回调路径：合成一帧 → reader_present → 上屏 */
    s_display = &display;
    pn_frame_clear(&frames[0], 15);
    pn_frame_rect(&frames[0], 200, 500, 280, 200, 0);
    const uint32_t tp = now_ms();
    reader_present(&display, &frames[0], PN_REFRESH_GL16);
    ESP_LOGI(TAG, "M4 present callback path %ums", (unsigned)(now_ms() - tp));'''
assert call_anchor in s
s = s.replace(call_anchor, new_call, 1)

open(P, "w", encoding="utf-8").write(s)
print("present callback added")
