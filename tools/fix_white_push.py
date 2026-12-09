"""fix_white_push.py — 修正白推：复制全部模式，逐模式打补丁"""
import re

P = r"D:\deepseek\pn_port\main\main.c"
s = open(P, encoding="utf-8").read()

start = s.index("/* ---------------------------------------------------------------- 白推")
end = s.index("void app_main(void) {")

new = r'''/* ---------------------------------------------------------------- 白推
 * 问题：LUT 中 (to=15, from=15) 为 HOLD，白区长期不被驱动 → 逐渐发灰。
 * 做法（pico_nano 同思路）：每个模式各复制一份 LUT 到 RAM，在最后一相把
 * 该对的动作改为 ERASE。flash 中的表只读，必须复制后再改。
 * ---------------------------------------------------------------- */
#define WP_MAX_MODES 4

typedef struct {
    EpdWaveformPhases phases[WP_MAX_MODES];
    EpdWaveformMode   mode[WP_MAX_MODES];
    const EpdWaveformPhases *ranges[WP_MAX_MODES][1];
    const EpdWaveformMode   *modes[WP_MAX_MODES];
    EpdWaveform       waveform;
    EpdWaveformTempInterval interval;
} white_push_t;

static white_push_t s_wp;

/* 把一段 LUT 的 (to=15, from=15) 在最后一相改为 ERASE(2) */
static void patch_phase_luts(uint8_t *luts, int phases) {
    uint8_t *last = luts + (size_t)(phases - 1) * 64u;
    last[15 * 4 + 3] = (uint8_t)((last[15 * 4 + 3] & 0xFCu) | 0x02u);
}

static bool install_white_push(EpdiyHighlevelState *hl) {
    if (!hl || !hl->waveform) return false;

    const EpdWaveform *src = hl->waveform;
    if (src->num_modes == 0 || src->num_modes > WP_MAX_MODES) return false;

    for (int i = 0; i < src->num_modes; i++) {
        const EpdWaveformMode *m = src->mode_data[i];
        const EpdWaveformPhases *ph = m->range_data[0];
        if (!ph || ph->phases == 0) return false;

        const size_t bytes = (size_t)ph->phases * 64u;
        uint8_t *luts = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL);
        if (!luts) return false;
        memcpy(luts, ph->luts, bytes);
        patch_phase_luts(luts, ph->phases);

        s_wp.phases[i].phases = ph->phases;
        s_wp.phases[i].phase_times = ph->phase_times;
        s_wp.phases[i].luts = luts;
        s_wp.ranges[i][0] = &s_wp.phases[i];
        s_wp.mode[i].type = m->type;
        s_wp.mode[i].temp_ranges = 1;
        s_wp.mode[i].range_data = s_wp.ranges[i];
        s_wp.modes[i] = &s_wp.mode[i];
    }

    s_wp.interval.min = 0;
    s_wp.interval.max = 50;
    s_wp.waveform.num_modes = src->num_modes;
    s_wp.waveform.num_temp_ranges = 1;
    s_wp.waveform.mode_data = s_wp.modes;
    s_wp.waveform.temp_intervals = &s_wp.interval;

    epd_hl_waveform(hl, &s_wp.waveform);
    return true;
}

'''

s = s[:start] + new + s[end:]
open(P, "w", encoding="utf-8").write(s)
print("white push rewritten (all modes)")
