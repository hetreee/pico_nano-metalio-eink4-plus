/*
 * pn_volkey.h — 本机音量键（TCA9555 P1.0/P1.1）采样与手势识别
 * / Volume-key (TCA9555 P1.0/P1.1) sampling and gesture recognition.
 *
 * 中文：config.h 的 EPD_IO_VOL_UP=8 / EPD_IO_VOL_DOWN=9 就是 TCA9555 的 P1.0/P1.1，
 * 低有效（与电源键 P1.7、官方 expander_button_input 的 idle_high 约定一致）。
 * 本模块只负责硬件采样、25 ms 去抖和长按重复，不碰产品状态、不定义键码；由输入
 * 任务周期调用 pn_volkey_poll()，再用 pn_volkey_take() 取事件，键码映射（音量+
 * → PN_KEY_1、音量- → PN_KEY_3）留在产品层完成，避免被 pn_key 的物理左↔中角色
 * 映射二次交换。
 *
 * English: config.h EPD_IO_VOL_UP=8 / EPD_IO_VOL_DOWN=9 are TCA9555 P1.0/P1.1,
 * active low (same idle-high convention as power key P1.7 and the vendor
 * expander_button_input). This module owns hardware sampling, 25 ms debounce and
 * long-press repeats only; it never touches product state or key codes. The input task
 * polls and takes events, while the key-code mapping (volume+ -> PN_KEY_1, volume- ->
 * PN_KEY_3) stays in the product layer so pn_key's physical left<->middle role remap
 * cannot swap it a second time.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/// 音量+（TCA9555 P1.0，低有效）/ Volume up (TCA9555 P1.0, active low)
#define PN_VOLKEY_UP 1u
/// 音量-（TCA9555 P1.1，低有效）/ Volume down (TCA9555 P1.1, active low)
#define PN_VOLKEY_DOWN 2u

/// 一次音量键事件：key 为 PN_VOLKEY_UP/PN_VOLKEY_DOWN，repeat=1 表示长按重复。
/// One volume-key event: key is PN_VOLKEY_UP/DOWN, repeat=1 marks a long-press repeat.
typedef struct {
    uint8_t key;    ///< PN_VOLKEY_UP / PN_VOLKEY_DOWN
    uint8_t repeat; ///< 0=短按（抬起时提交）；1=长按后的连续重复 / 0 short on release; 1 long-press repeat
} pn_volkey_event_t;

/// 清空队列与电平基线；下一次采样只建立基线、不产生事件（用于上电/睡眠唤醒后）。
/// Drop queued events and the level baseline; the next poll only re-baselines without
/// emitting events (used at boot and after a sleep resume, where the port direction
/// switch can leave a transient low).
void pn_volkey_reset(void);

/// 采一次 TCA9555 Port1 并推进去抖/长按时序；调用间隔决定时间精度，建议 ≤50 ms。
/// Sample TCA9555 Port1 once and advance debounce/long-press timing; the caller's
/// period sets timing accuracy (<=50 ms is recommended). Never blocks on a failed bus
/// read: the previous state is kept, so a fault cannot synthesize a key.
void pn_volkey_poll(uint64_t now_ms);

/// 取一个已识别事件；key/repeat 见 pn_volkey_event_t。无事件返回 false。
/// Take one recognized event (see pn_volkey_event_t); false when the queue is empty.
bool pn_volkey_take(pn_volkey_event_t *event);
