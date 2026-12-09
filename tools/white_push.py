"""white_push.py — 白推：给 (15→15) 加一次 ERASE（RAM 副本，不改 flash 只读表）"""
P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

if "install_white_push" in s:
    print("already patched")
    raise SystemExit

helper = r'''
/* ---------------------------------------------------------------- 白推
 * 问题：LUT 中 (to=15, from=15) 为 HOLD，白区长期不被驱动 → 逐渐发灰。
 * 做法（pico_nano 同思路）：在 RAM 副本的最后一个相上，把该对改为 ERASE。
 * 说明：flash 中的波形表是只读的，必须复制后再改。
 * ---------------------------------------------------------------- */
typedef struct {
    EpdWaveformPhases phases;
    EpdWaveformMode   mode;
    EpdWaveform       waveform;
    const EpdWaveformPhases *ranges[1];
    const EpdWaveformMode   *modes[1];
    EpdWaveformTempInterval interval;
} white_push_t;

static white_push_t s_wp;

static bool install_white_push(EpdiyHighlevelState *hl) {
    if (!hl || !hl->waveform || hl->waveform->num_modes == 0) return false;

    const EpdWaveformMode *mode = hl->waveform->mode_data[0];
    const EpdWaveformPhases *ph = mode->range_data[0];
    if (!ph || ph->phases == 0) return false;

    const size_t bytes = (size_t)ph->phases * 64u;
    uint8_t *luts = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL);
    if (!luts) return false;
    memcpy(luts, ph->luts, bytes);

    /* 相位表布局：[phase][to][from/4]，2 bit/pair，MSB = from0
     * (to=15, from=15) = 最后一相 data[15][3] 的最低两位 → 置为 ERASE(2) */
    uint8_t *last = luts + (size_t)(ph->phases - 1) * 64u;
    last[15 * 4 + 3] = (uint8_t)((last[15 * 4 + 3] & 0xFCu) | 0x02u);

    s_wp.phases.phases = ph->phases;
    s_wp.phases.phase_times = ph->phase_times;
    s_wp.phases.luts = luts;
    s_wp.ranges[0] = &s_wp.phases;
    s_wp.mode.type = mode->type;
    s_wp.mode.temp_ranges = 1;
    s_wp.mode.range_data = s_wp.ranges;
    s_wp.modes[0] = &s_wp.mode;
    s_wp.interval.min = 0;
    s_wp.interval.max = 50;
    s_wp.waveform.num_modes = 1;
    s_wp.waveform.num_temp_ranges = 1;
    s_wp.waveform.mode_data = s_wp.modes;
    s_wp.waveform.temp_intervals = &s_wp.interval;

    epd_hl_waveform(hl, &s_wp.waveform);
    return true;
}

'''

anchor = "void app_main(void) {"
assert anchor in s
s = s.replace(anchor, helper + anchor, 1)

# 调用点：VCOM 与白边设置之后
call_anchor = "    epd_lcd_prime_white_border(true);"
assert call_anchor in s
s = s.replace(call_anchor,
              call_anchor + '\n    ESP_LOGI(TAG, "white push: %s", install_white_push(EpdPanel_GetHighlevelState()) ? "on" : "off");',
              1)

open(P, "w", encoding="utf-8").write(s)
print("white push installed")
