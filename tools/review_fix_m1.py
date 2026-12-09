"""review_fix_m1.py — 复审修正：空指针、返回值检查、面板尺寸断言"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

# 1) 面板尺寸断言（防止硬编码与实际不符）
old = """    static edc_port_t port;
    const int rc = edc_port_init(&port, &ops, PANEL_W, PANEL_H, FB_STRIDE, &cfg);
    ESP_LOGI(TAG, "edc_port_init rc=%d", rc);"""
new = """    if (epd_width() != PANEL_W || epd_height() != PANEL_H) {
        ESP_LOGE(TAG, "panel size mismatch: %dx%d", epd_width(), epd_height());
        for (;;) vTaskDelay(pdMS_TO_TICKS(10000));
    }

    static edc_port_t port;
    const int rc = edc_port_init(&port, &ops, PANEL_W, PANEL_H, FB_STRIDE, &cfg);
    if (rc != 0) {
        ESP_LOGE(TAG, "edc_port_init failed rc=%d", rc);
        for (;;) vTaskDelay(pdMS_TO_TICKS(10000));
    }
    ESP_LOGI(TAG, "edc_port_init rc=%d", rc);"""
assert old in s
s = s.replace(old, new, 1)

# 2) 帧缓冲空指针检查
old2 = """    EpdiyHighlevelState *hl = EpdPanel_GetHighlevelState();
    uint8_t *fb = epd_hl_get_framebuffer(hl);"""
new2 = """    EpdiyHighlevelState *hl = EpdPanel_GetHighlevelState();
    uint8_t *fb = hl ? epd_hl_get_framebuffer(hl) : NULL;
    if (!fb) {
        ESP_LOGE(TAG, "framebuffer unavailable");
        for (;;) vTaskDelay(pdMS_TO_TICKS(10000));
    }"""
assert old2 in s
s = s.replace(old2, new2, 1)

open(P, "w", encoding="utf-8").write(s)
print("review fixes applied: 3")
