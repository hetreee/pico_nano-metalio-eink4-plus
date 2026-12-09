"""m2_policy_test.py — M2：把 24 次局刷→全刷策略接到真实刷新路径并验证"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

# 1) 画实心矩形的小工具（放在 draw_ramp16 之后）
anchor = "void app_main(void) {"
helper = r"""/* 在帧缓冲上画实心矩形（4bpp，偶像素低半字节） */
static void draw_rect(uint8_t *fb, int x0, int y0, int w, int h, unsigned level) {
    const unsigned px = level & 0x0F;
    for (int y = y0; y < y0 + h && y < PANEL_H; y++) {
        uint8_t *row = fb + (size_t)y * FB_STRIDE;
        for (int x = x0; x < x0 + w && x < PANEL_W; x++) {
            if (x & 1) row[x >> 1] = (uint8_t)((row[x >> 1] & 0x0Fu) | (uint8_t)(px << 4));
            else       row[x >> 1] = (uint8_t)((row[x >> 1] & 0xF0u) | (uint8_t)px);
        }
    }
}

"""
assert anchor in s
s = s.replace(anchor, helper + anchor, 1)

# 2) 在心跳循环前插入策略验证
old_tail = """    for (;;) {
        ESP_LOGI(TAG, "alive heap=%u", (unsigned)esp_get_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}"""
new_tail = r"""    /* M2：局刷策略验证——移动小方块 30 次，第 24 次应自动升级为全刷 */
    ESP_LOGI(TAG, "=== M2 partial policy test (partials_per_full=%d) ===",
             port.pol.partials_per_full);
    for (int i = 0; i < 30; i++) {
        const int x = (i * 24) % (PANEL_W - 80);
        draw_rect(fb, x, PANEL_H / 2, 80, 80, 0);
        const int rc2 = edc_port_show(&port, fb, 80 * 80, 0);
        ESP_LOGI(TAG, "partial %2d rc=%d partials=%d full=%u", i, rc2,
                 port.pol.partials, (unsigned)port.pol.full_count);
        vTaskDelay(pdMS_TO_TICKS(120));
    }
    ESP_LOGI(TAG, "M2 policy test done: partials=%d full=%u fail=%u",
             port.pol.partials, (unsigned)port.pol.full_count, (unsigned)port.pol.fail_count);

    for (;;) {
        ESP_LOGI(TAG, "alive heap=%u", (unsigned)esp_get_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}"""
assert old_tail in s
s = s.replace(old_tail, new_tail, 1)

open(P, "w", encoding="utf-8").write(s)
print("M2 policy test wired")
