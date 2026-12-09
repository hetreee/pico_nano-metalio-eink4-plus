/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_volkey.c — 本机音量键（TCA9555 P1.0/P1.1）采样、去抖与长按重复
 * / Volume-key (TCA9555 P1.0/P1.1) sampling, debounce and long-press repeat.
 *
 * 中文：EPD_IO_VOL_UP=8 / EPD_IO_VOL_DOWN=9 是 TCA9555 的 P1.0/P1.1，低有效。
 * 输入任务每轮调用 pn_volkey_poll()（触摸中 10 ms 一轮，空闲等触摸中断时 ≤50 ms），
 * 本模块只产出“短按 / 长按重复”事件，不定义产品键码；音量+→PN_KEY_1、
 * 音量-→PN_KEY_3 的映射与投递在 device_async.c 完成，位于 pn_key 的物理左↔中
 * 角色映射之后，因此不会被二次交换。
 *
 * 时序（与官方 expander_button_input 的 30 ms 去抖同量级，按任务书取 25 ms）：
 *   - 原始电平变化后在 25 ms 内不再变化，才承认按下/抬起；
 *   - 按下满 400 ms 发第一次重复，此后每 300 ms 一次，抬起立即停止；
 *   - 未满 400 ms 就抬起的，在抬起时提交一次短按；长按结束不再补发短按。
 * 读总线失败时保持上次状态并限频告警，绝不因一次 I2C 故障伪造按键。
 *
 * English: EPD_IO_VOL_UP=8 / EPD_IO_VOL_DOWN=9 are TCA9555 P1.0/P1.1, active low.
 * The input task polls each pass (10 ms while busy, <=50 ms when waiting for the touch
 * interrupt) and this module emits only short / long-repeat events, never product key
 * codes: volume+ -> PN_KEY_1 and volume- -> PN_KEY_3 are mapped and delivered in
 * device_async.c, after pn_key's physical left<->middle role remap, so the role cannot
 * be swapped twice.
 *
 * Timing (same order as the vendor expander_button_input's 30 ms debounce; 25 ms per
 * the task spec):
 *   - a raw change is accepted only after 25 ms of stability;
 *   - a press held 400 ms emits the first repeat, then one every 300 ms, and stops on
 *     release;
 *   - a release before 400 ms submits one short event; an ended long press never adds
 *     a trailing short.
 * A failed bus read keeps the previous state with a rate-limited warning, so one I2C
 * fault can never synthesize a key.
 */
#include "pn_volkey.h"

#include <stddef.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "config.h"
#include "tca9555.h"

#define TAG "VOLKEY"

/// 音量键在 TCA9555 Port1；config.h 的 8/9 即 P1.0/P1.1。/ Volume keys sit on TCA9555 Port1; 8/9 in config.h are P1.0/P1.1.
#define VOLKEY_PORT 1
#define VOLKEY_UP_BIT (1u << ((unsigned)EPD_IO_VOL_UP & 7u))
#define VOLKEY_DOWN_BIT (1u << ((unsigned)EPD_IO_VOL_DOWN & 7u))
_Static_assert(EPD_IO_VOL_UP >= 8 && EPD_IO_VOL_UP < 16, "volume+ must be on TCA9555 Port1");
_Static_assert(EPD_IO_VOL_DOWN >= 8 && EPD_IO_VOL_DOWN < 16, "volume- must be on TCA9555 Port1");
_Static_assert(EPD_IO_VOL_UP != EPD_IO_VOL_DOWN, "volume keys must use different pins");

#define VOLKEY_DEBOUNCE_MS 25u   ///< 去抖窗口 / Debounce window
#define VOLKEY_LONG_MS 400u      ///< 长按阈值，到点发第一次重复 / Long-press threshold, first repeat
#define VOLKEY_REPEAT_MS 300u    ///< 长按重复间隔 / Long-press repeat interval
#define VOLKEY_QUEUE_SIZE 8u     ///< 事件队列；输入任务每轮清空，正常不会满 / Event queue; drained every input pass
#define VOLKEY_SHORT_LOG_MIN_MS 200u   ///< 短按日志限频 / Short-event log rate limit
#define VOLKEY_REPEAT_LOG_MIN_MS 1000u ///< 重复日志限频 / Repeat log rate limit
#define VOLKEY_BUS_LOG_MIN_MS 60000u   ///< 读失败告警限频 / Bus-failure log rate limit

typedef struct {
    bool initialized;      ///< 首次采样只建基线 / first sample only establishes the baseline
    bool raw_down;         ///< 最近一次原始电平（按下=true）/ latest raw level (pressed=true)
    bool stable_down;      ///< 去抖后的按住状态 / debounced pressed state
    bool repeat_fired;     ///< 本轮已发过重复 / this press already emitted repeats
    uint64_t edge_ms;      ///< 原始电平最后一次变化的时刻 / last raw edge timestamp
    uint64_t repeat_due_ms;///< 下一次重复的最早时刻 / earliest time of the next repeat
    uint64_t last_log_ms;  ///< 最近一次事件日志时刻 / last event-log timestamp
} volkey_state_t;

static const uint8_t s_bits[2] = {VOLKEY_UP_BIT, VOLKEY_DOWN_BIT};
static const uint8_t s_ids[2] = {PN_VOLKEY_UP, PN_VOLKEY_DOWN};
static const char *const s_names[2] = {"up", "down"};

static volkey_state_t s_state[2];
static pn_volkey_event_t s_queue[VOLKEY_QUEUE_SIZE];
static unsigned s_head;
static unsigned s_count;
static uint64_t s_bus_log_ms;

static void volkey_push(unsigned index, bool repeat) {
    if (s_count >= VOLKEY_QUEUE_SIZE) return;
    pn_volkey_event_t *event = &s_queue[(s_head + s_count) % VOLKEY_QUEUE_SIZE];
    event->key = s_ids[index];
    event->repeat = repeat ? 1u : 0u;
    ++s_count;
}

/// 事件日志限频：短按 200 ms、重复 1 s 最多一条 / rate-limited event log: one short per 200 ms, one repeat per 1 s
static void volkey_log(unsigned index, bool repeat, uint64_t now_ms) {
    volkey_state_t *state = &s_state[index];
    const uint64_t min_ms = repeat ? VOLKEY_REPEAT_LOG_MIN_MS : VOLKEY_SHORT_LOG_MIN_MS;
    if (state->last_log_ms != 0u && now_ms - state->last_log_ms < min_ms) return;
    state->last_log_ms = now_ms;
    ESP_LOGI(TAG, "key=%s event=%s", s_names[index], repeat ? "long-repeat" : "short");
}

/// 单键状态机：25 ms 去抖 + 400 ms 长按 + 300 ms 重复 / one key: 25 ms debounce, 400 ms hold, 300 ms repeat
static void volkey_poll_one(unsigned index, bool raw_down, uint64_t now_ms) {
    volkey_state_t *state = &s_state[index];

    if (!state->initialized) {
        state->initialized = true;
        state->raw_down = raw_down;
        state->stable_down = raw_down;
        state->edge_ms = now_ms;
        return;
    }

    if (raw_down != state->raw_down) {
        state->raw_down = raw_down;
        state->edge_ms = now_ms;
    }

    if (state->raw_down != state->stable_down && now_ms - state->edge_ms >= VOLKEY_DEBOUNCE_MS) {
        state->stable_down = state->raw_down;
        if (state->stable_down) {
            state->repeat_fired = false;
            state->repeat_due_ms = now_ms + VOLKEY_LONG_MS;
        } else if (!state->repeat_fired) {
            /* 短按在抬起时提交；长按已经由重复事件表达，结束时不补发短按。
             * A short press is submitted on release; a long press is already expressed by
             * repeats, so no trailing short is added. */
            volkey_push(index, false);
            volkey_log(index, false, now_ms);
        }
    }

    /* 只在原始电平仍为按下时重复：抬起沿的 25 ms 去抖窗口里不再多补一次翻页。
     * Repeat only while the raw level is still down: the 25 ms release-debounce window
     * must not add one more page turn. */
    if (!state->stable_down || !state->raw_down || now_ms < state->repeat_due_ms) return;
    state->repeat_fired = true;
    volkey_push(index, true);
    volkey_log(index, true, now_ms);
    state->repeat_due_ms = now_ms + VOLKEY_REPEAT_MS;
}

void pn_volkey_reset(void) {
    memset(s_state, 0, sizeof(s_state));
    memset(s_queue, 0, sizeof(s_queue));
    s_head = 0;
    s_count = 0;
    s_bus_log_ms = 0;
}

void pn_volkey_poll(uint64_t now_ms) {
    uint8_t port = 0;
    const esp_err_t err = tca9555_read_input(VOLKEY_PORT, &port);
    if (err != ESP_OK) {
        if (s_bus_log_ms == 0u || now_ms - s_bus_log_ms >= VOLKEY_BUS_LOG_MIN_MS) {
            s_bus_log_ms = now_ms;
            ESP_LOGW(TAG, "port%d read failed (%s); keeping state", VOLKEY_PORT, esp_err_to_name(err));
        }
        return;
    }
    for (unsigned i = 0; i < 2; ++i) {
        volkey_poll_one(i, (port & s_bits[i]) == 0u, now_ms);
    }
}

bool pn_volkey_take(pn_volkey_event_t *event) {
    if (event == NULL || s_count == 0u) return false;
    *event = s_queue[s_head];
    s_head = (s_head + 1u) % VOLKEY_QUEUE_SIZE;
    --s_count;
    return true;
}
