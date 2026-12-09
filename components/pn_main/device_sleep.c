/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：等按键空闲，使用IOE_INT与定时复核浅睡，由 PMU 电源键或启用的屏幕双击解锁。
 * English: wait for key idle, light-sleep with IOE_INT and timer checks, and accept a new PMU key or an enabled double tap.
 * 冻结：不支持拿起唤醒；不改变PMU设置。/ Frozen: no pickup wake; PMU settings untouched.
 */
#include "device_sleep.h"
#include "device_wakekey.h"
#include "pn_wakekey.h" ///< 共享 INT（GPIO2）的锁存清除/挂载状态 / shared-INT latch clear and arm state
#include "pn_key.h"
#include "pn_tap.h"
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#if defined(CONFIG_PM_ENABLE) && CONFIG_PM_ENABLE
#include "esp_pm.h"
static esp_pm_lock_handle_t sleep_guard;
#endif
#include "device_card_presence.h"
#include <stddef.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "read_pico_board.h"
#include "read_pico_pmu.h"
#if defined(CONFIG_PN_DIAG_NO_LOCK_SLEEP) && CONFIG_PN_DIAG_NO_LOCK_SLEEP
#include "device_test_console.h"
#define PN_LOCK_SLEEP 0 ///< 诊断镜像锁屏只轮询，USB串口保持在线 / Diagnostic images only poll while locked, keeping USB serial alive
#else
#define PN_LOCK_SLEEP 1 ///< 产品镜像锁屏浅睡 / Product images light-sleep while locked
#endif
static const char *TAG="pn_sleep";
static pn_device_sleep_stats_t last;
pn_device_sleep_stats_t pn_device_sleep_stats(void){return last;}
static int64_t now_ms(void){return esp_timer_get_time()/1000;}
static const char *media_reason="not-entered";
bool pn_device_sleep_media_unchanged(void){return media_reason==NULL;}
const char *pn_device_sleep_media_reason(void){return media_reason?media_reason:"unchanged";}
/// 保留首次原因，不把后续共享中断覆盖成另一种误导原因。/ Retain the first reason rather than overwrite it with a later shared interrupt.
static void media_uncertain(const char *reason){if(!media_reason){media_reason=reason;ESP_LOGW(TAG,"Sleep continuity lost reason=%s at_ms=%lld",reason,(long long)now_ms());}}
enum {CW_INT=1u<<2,SY_PGOOD=1u<<5,SD_CD=1u<<6};
typedef struct {
    uint8_t previous; ///< 上次成功读取的输入位 / Last successfully read input bits
    uint8_t before,failed_before,failed_after; ///< 本轮之前及首次失效的原始输入 / Previous sample and raw inputs at the first invalidation
    bool known; ///< 有可比较的原始快照 / A raw comparison snapshot is available
    bool failure_sample; ///< 首次失效存在可报告的原始输入 / Raw inputs are available for the first invalidation
    unsigned pmu_irqs; ///< 仅CW_INT变化且卡检测稳定的中断数 / IRQs with only CW_INT changed and stable card detect
} sleep_inputs_t;
/// 唤醒汇总保留首次失效输入，串口晚接也能看到，不在轮询中重复打印。/ Retain first-failure inputs for the wake summary even if serial connects late; never print repeatedly while polling.
static void inputs_uncertain(sleep_inputs_t *state,const char *reason,uint8_t before,uint8_t after){
    if(!media_reason){state->failed_before=before;state->failed_after=after;state->failure_sample=true;}
    media_uncertain(reason);
}
/// 用读输入替换盲清INT，卡检测和未知变化不能被PMU队列消费掩盖。/ Replace blind IRQ clearing with input reads so PMU draining cannot hide card or unknown changes.
static uint8_t sample_inputs(sleep_inputs_t *state){
    uint8_t value=0;pn_status_t status=pn_device_card_inputs(&value);
    if(status!=PN_OK){state->known=false;inputs_uncertain(state,"ioe-read",state->previous,0xff);return 0;}
    uint8_t changed=state->known?(value^state->previous)&(CW_INT|SY_PGOOD|SD_CD):0;
    if(value&SD_CD)inputs_uncertain(state,"card-removed",state->previous,value);
    else if(changed&SD_CD)inputs_uncertain(state,"card-change",state->previous,value);
    else if(changed&SY_PGOOD)inputs_uncertain(state,"ioe-change",state->previous,value);
    state->before=state->previous;state->previous=value;state->known=true;return changed;
}
/* 电源键有效松开150ms才算空闲；其他共享中断不能阻止解锁。/ Require a valid released key for 150 ms; unrelated shared interrupts cannot prevent unlocking. */
static bool wait_key_idle(int timeout_ms,bool watch_new,bool *new_key,sleep_inputs_t *inputs){
    int64_t start=now_ms(),high_from=0;
    bool released=false;
    while(now_ms()-start<timeout_ms){
        (void)sample_inputs(inputs);
        if(!watch_new)read_pico_pmu_drain_events();
        bool valid=read_pico_pmu_poll()==ESP_OK && read_pico_pmu_get()->status_ok;
        bool held=!valid || (read_pico_pmu_get()->key_state&0x01)!=0;
        bool key=watch_new && read_pico_pmu_take_key_wakeup();
        if(watch_new && released && (key || (valid && held)))*new_key=true;
        if(!held)released=true;
        if(!held){if(!high_from)high_from=now_ms();if(now_ms()-high_from>=150)return true;}
        else high_from=0;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return false;
}
/// 退出时归还本适配器的显式唤醒源，不能污染之后的自动浅睡。/ Release this adapter's explicit wake sources without leaking them into later automatic light sleep.
static void wake_sources_close(void){
    pn_device_wakekey_disarm();
    (void)gpio_wakeup_disable((gpio_num_t)READ_PICO_IOE_INT_GPIO);
    (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
}
static sleep_inputs_t handoff_inputs;
static bool handoff_started;
bool pn_device_sleep_handoff_begin(void){
    media_reason=NULL;handoff_inputs=(sleep_inputs_t){0};handoff_started=true;
    (void)sample_inputs(&handoff_inputs);
    if(handoff_inputs.known && (handoff_inputs.previous&SY_PGOOD))media_uncertain("rails-pgood");
    return handoff_inputs.known && !(handoff_inputs.previous&SY_PGOOD);
}
void pn_device_sleep_handoff_end(void){
    bool low=gpio_get_level((gpio_num_t)READ_PICO_IOE_INT_GPIO)==0;
    uint8_t changed=sample_inputs(&handoff_inputs);
    // 共享 INT 为低可能只是 TCA9555 的锁存（唤醒按键/方向切换），先读口释放再判定；
    // 否则一次正常解锁会被记成 restore-irq，唤醒后被迫冷开书。
    // A low shared INT may be only the TCA9555 latch (wake key / direction change); release
    // it before judging, or an ordinary unlock becomes restore-irq and forces a cold reopen.
    if(low)low=pn_board_wakekey_clear_pending()==0;
    if(low && changed!=CW_INT)inputs_uncertain(&handoff_inputs,"restore-irq",handoff_inputs.before,handoff_inputs.previous);
    handoff_started=false;
}
typedef struct {
    const pn_device_sleep_touch_t *port;
    pn_double_tap_t taps;
    pn_key_t middle;
    bool armed,poll_only;
    const char *accepted;
} lock_touch_t;

// 空闲时用触控中断唤醒；接触或中断不可用时才缩短采样周期。/ Use the touch IRQ at idle; sample faster during contacts or without a working wake IRQ.
static unsigned touch_wait_ms(lock_touch_t *t,bool gpio_enabled){
    if(!t->port)return 500;
    bool arm=PN_LOCK_SLEEP && gpio_enabled && !t->poll_only && !t->middle.down && !t->taps.down && !t->taps.pending && !t->taps.blocked && !t->port->low();
    if(arm!=t->armed){
        if(t->port->irq(arm))t->armed=arm;
        else{t->poll_only=true;t->armed=false;}
    }
    return t->armed?500u:20u;
}
static bool sleep_until_key(lock_touch_t *touch){
    if(!handoff_started)pn_device_sleep_handoff_begin();
    handoff_started=false;
    bool early_key=false;
    if(!wait_key_idle(800,true,&early_key,&handoff_inputs)){media_uncertain("entry-key-busy");ESP_LOGW(TAG,"Lock key not idle; staying awake");return false;}
    if(early_key){ESP_LOGI(TAG,"Wake key received while preparing sleep");return true;}
    // TCA9555 INT#（GPIO2）是电源键 P1.7 与其它输入共享的开漏线；先配成浅睡唤醒源。
    // The TCA9555 INT# (GPIO2) is the open-drain line shared by power key P1.7 and other inputs; arm it first.
    esp_err_t error=pn_device_wakekey_arm()?ESP_OK:ESP_FAIL;
    if(error!=ESP_OK){last.error=error;media_uncertain("gpio-wake-setup");ESP_LOGW(TAG,"TCA INT wake unavailable; staying awake");return false;}
    error=esp_sleep_enable_gpio_wakeup(); // 触摸等普通 GPIO 唤醒仍走这条总开关 / touch and plain-GPIO wake still use this trigger
    if(error!=ESP_OK){last.error=error;wake_sources_close();
        media_uncertain("gpio-wake-setup");ESP_LOGW(TAG,"GPIO wake trigger unavailable; staying awake");return false;}
    // 不能仅依赖读清式扩展器中断：500ms复核PMU队列，不刷新屏幕，也不访问TF。
    // A read-cleared expander IRQ cannot be the only wake path: check the PMU queue every 500 ms without drawing or accessing TF.
    error=esp_sleep_enable_timer_wakeup(500000);
    if(error!=ESP_OK){last.error=error;media_uncertain("timer-setup");wake_sources_close();ESP_LOGW(TAG,"Wake timer unavailable; staying awake");return false;}
    unsigned poll_failures=0,timers=0,gpios=0,other=0,pending=0,held=0,reject_retries=0;
    bool woke=false;esp_sleep_wakeup_cause_t cause=ESP_SLEEP_WAKEUP_TIMER;
    bool gpio_enabled=true;
    // 只在本次锁屏第一次确认“共享线空闲、连续性未失效”时打印，避免 500ms 复核刷屏。
    // Print only once per lock session when the shared line is idle and continuity still holds.
    bool continuity_logged=false;
    // 共享 INT 持续为低的提示也只打一次。/ Warn once when the shared INT stays asserted.
    bool held_logged=false;
    int64_t gpio_retry_at=0;
#if PN_LOCK_SLEEP
    unsigned short_wakes=0;
#endif
    for(;;){
        // 先保留原始输入再消费PMU；读清扩展器不代表PMU队列为空，首次入睡前的新按键也有效。
        // Capture raw handoff_inputs before draining the PMU: reading the expander does not empty the PMU queue, and a new key before the first sleep is valid too.
        bool touch_low=touch->port && touch->port->low();
        bool low=gpio_get_level((gpio_num_t)READ_PICO_IOE_INT_GPIO)==0;
        uint8_t changed=sample_inputs(&handoff_inputs);
        bool key=read_pico_pmu_take_key_wakeup();
#if !PN_LOCK_SLEEP
        key=key || pn_device_test_console_take_power();
#endif
        bool valid=read_pico_pmu_poll()==ESP_OK && read_pico_pmu_get()->status_ok;
        if(key || (valid && (read_pico_pmu_get()->key_state&1u)))break;
        poll_failures=valid?0:poll_failures+1;
        if(poll_failures>=3){media_uncertain("pmu-status");wake_sources_close();ESP_LOGW(TAG,"PMU status unavailable; returning to awake key polling");return false;}
        if(touch->port){
            int x=0,y=0;bool ending=false;
            int count=touch->port->sample(touch->port->ctx,&x,&y,&ending);
            uint64_t at=(uint64_t)now_ms();
            if(touch->port->double_tap && pn_double_tap_feed(&touch->taps,count,x,y,ending,at))touch->accepted="double-tap";
            if(touch->port->middle_hold){
                int key=-1;
                // 全局对调后物理中键返回导航角色 PN_KEY_1；中键长按唤醒仍绑定物理中键（设置页文案不变）。
                // After the global swap the physical middle pad returns nav role PN_KEY_1; middle-hold wake stays bound to the physical middle pad (settings text unchanged).
                // 仅用首次 UP 的坐标补齐长按时长，重复的 UP 继续计入松手消抖。/ Use the first UP to finish timing an active hold; repeated UP reports count toward release debounce.
                if(ending && count==0 && touch->middle.down && touch->middle.empty==0)
                    (void)pn_key_feed(&touch->middle,1,x,y,true,at,&key);
                if((count>0 || ending) && pn_key_hit(x,y)!=PN_KEY_1)pn_key_cancel(&touch->middle);
                bool held=touch->middle.fired && !touch->middle.cancelled && touch->middle.key==PN_KEY_1;
                (void)pn_key_feed(&touch->middle,count<0?0u:(unsigned)count,x,y,count>=0,at,&key);
                // 确认抬手后交还输入，避免同一次长按再次锁屏。/ Return input only after release so the same hold cannot relock.
                if(held && !touch->middle.down && count==0)touch->accepted="middle-hold";
            }
            // 扩展器中断仍有独立锁存；触控线单独唤醒时保留卡连续性。/ The expander latches its own IRQ; a touch-only wake preserves card continuity.
            if(woke && cause==ESP_SLEEP_WAKEUP_GPIO && touch->armed && !low && !changed && (touch_low || count>0))woke=false;
        }
        // TCA9555 的 INT# 是“读输入口才释放”的锁存：电源键/音量键/加速度计在 P1，睡眠循环
        // 只读 P0（卡检测），所以 P1 的事件会一直把 GPIO2 拉低。挂载后复查并读口释放，
        // 释放了说明只是旧锁存，不是睡眠期间的新中断；仍为低才进入 held-irq 定时复核。
        // The TCA9555 INT# is released only by reading the input ports. P1 carries the
        // power/volume keys while the sleep loop reads only P0, so a P1 event keeps GPIO2 low.
        // Release it and re-check after arming: a released line is a stale latch, not a new IRQ
        // during sleep; only a line still low falls through to the held-irq timer path.
        if(low){
            low=pn_board_wakekey_clear_pending()==0;
            // 线刚被读口释放：挂载时若因线低而跳过 EXT1，这里补挂一次，保证电源键仍走
            // 电平唤醒，而不是只依赖 500ms 定时复核。
            // The line was just released by the port read. If arming skipped EXT1 because the
            // line was low, re-arm here so the power key still uses the level wake instead of
            // relying only on the 500 ms timer poll.
            if(!low && gpio_enabled){
                error=pn_device_wakekey_arm()?ESP_OK:ESP_FAIL;
                if(error==ESP_OK)error=esp_sleep_enable_gpio_wakeup();
                if(error!=ESP_OK){last.error=error;media_uncertain("gpio-wake-setup");wake_sources_close();return false;}
            }
        }
        if(low)pending++;
        // TCA INT 走 EXT1 或普通 GPIO 都是同一根共享线；归因规则必须一致，否则充电事件会被误记成介质失效。
        // The TCA INT arrives via EXT1 or plain GPIO on the same shared line; both need the same attribution,
        // otherwise a charger event would be recorded as lost media continuity.
        bool tca_wake=woke && (cause==ESP_SLEEP_WAKEUP_GPIO || cause==ESP_SLEEP_WAKEUP_EXT1);
        // 共享 INT 是“唤醒线”，不是介质证据：刚挂载时它可能本来就被 TCA 锁存拉着，
        // 这既不是睡眠期间的新中断，也不能证明卡被拔。只有原始输入真的变了才否定连续性；
        // GPIO2 本身被排除在 pending-irq 之外（它刚被挂成唤醒源，不应成为中止理由）。
        // The shared INT is the wake line, not media evidence: right after arming it may
        // already be held by the TCA latch, which is neither a new IRQ during sleep nor proof
        // of card removal. Only a real raw-input transition may invalidate continuity; GPIO2
        // itself is excluded from pending-irq because it was just armed as the wake source.
        if(low || tca_wake){
            if(changed==CW_INT)handoff_inputs.pmu_irqs++;
            // 其它原始输入变化已由 sample_inputs 记录具体原因；GPIO2 自身为低不置 pending-irq。
            // Other raw-input transitions were already attributed by sample_inputs; GPIO2 being
            // low by itself never raises pending-irq.
        }else if(woke && cause!=ESP_SLEEP_WAKEUP_TIMER)inputs_uncertain(&handoff_inputs,"nonkey-wake",handoff_inputs.before,handoff_inputs.previous);
        // 挂载与清锁存之后确认共享线空闲，睡眠连续性成立；这一行能直接证明 pending-irq 误判已消失。
        // Confirm the shared line is idle after arming/clearing: continuity holds, proving the
        // pending-irq false positive is gone.
        if(!continuity_logged && !low && media_reason==NULL){
            continuity_logged=true;
            ESP_LOGI(TAG,"continuity ok wakekey=%s gpio=%d level=%d at_ms=%lld",pn_board_wakekey_method(),
                     (int)READ_PICO_IOE_INT_GPIO,(int)!low,(long long)now_ms());
        }
        woke=false;
        if(touch->accepted)break;
        // 持续低电平改用500ms定时浅睡，避免20ms清醒轮询；仍复核PMU按键。/ A held-low IRQ uses 500 ms timer-only sleep instead of awake 20 ms polling; PMU keys remain checked.
        bool held_low=gpio_get_level((gpio_num_t)READ_PICO_IOE_INT_GPIO)==0;
        // 已观测到仅CW_INT变化时，PMU确认事件可再次触发扩展器；仅低电平时重读一次，仍检查卡位/PGOOD与读错。
        // After an observed CW_INT-only change, PMU ACK can reassert the expander IRQ; reread once if low, preserving card/PGOOD/error checks.
        if(held_low && changed==CW_INT){(void)sample_inputs(&handoff_inputs);held_low=gpio_get_level((gpio_num_t)READ_PICO_IOE_INT_GPIO)==0;}
        if(held_low){
            held++;
            // 共享 INT 持续为低只说明电平唤醒暂时不可用（按键按住/外设拉住），不是介质证据：
            // 保留连续性并改用定时复核继续睡。只在本次锁屏首次提示，避免 500ms 刷屏。
            // A held shared INT only makes the level wake unusable (held key / external driver),
            // it is not media evidence: keep continuity and fall back to timer polling. Warn once.
            if(!held_logged){held_logged=true;ESP_LOGW(TAG,"shared-int held low gpio=%d; timer-only, continuity kept",(int)READ_PICO_IOE_INT_GPIO);}
        }
        last.pending=pending;last.held=held;
        bool timer_only=held_low || now_ms()<gpio_retry_at;
        if(timer_only && gpio_enabled){
            // INT# 持续为低（按键按住/充电事件）时撤掉共享 INT 与触摸的 GPIO 唤醒，改用定时复核。
            // With INT# held low (key held / charger event), drop shared-INT and touch GPIO wake and use the timer.
            pn_device_wakekey_disarm();
            error=gpio_wakeup_disable((gpio_num_t)READ_PICO_IOE_INT_GPIO);
            if(error==ESP_OK)error=esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
            if(error!=ESP_OK){last.error=error;media_uncertain("gpio-disable");wake_sources_close();return false;}
            gpio_enabled=false;
        }else if(!timer_only && !gpio_enabled){
            error=pn_device_wakekey_arm()?ESP_OK:ESP_FAIL;
            if(error==ESP_OK)error=esp_sleep_enable_gpio_wakeup();
            if(error!=ESP_OK){last.error=error;media_uncertain("gpio-wake-setup");wake_sources_close();return false;}
            gpio_enabled=true;
        }
        unsigned wait_ms=touch_wait_ms(touch,gpio_enabled);
#if PN_LOCK_SLEEP
        if(!gpio_enabled)last.timer_only++;
        // 每次显式睡眠前重设唤醒定时器。/ Restore the wake timer before every explicit sleep.
        error=esp_sleep_enable_timer_wakeup(wait_ms*1000u);
        if(error!=ESP_OK){last.error=error;media_uncertain("timer-setup");wake_sources_close();return false;}
        int64_t sleep_at=esp_timer_get_time();last.attempts++;
        error=esp_light_sleep_start();
        // ESP_ERR_SLEEP_REJECT 是枚举值而非宏（IDF 6.1.1 esp_sleep.h），不能用 #ifdef 判断；
        // 它表示“唤醒源在入睡前已触发”，必须单独恢复，不能当成致命的睡眠失败。
        // ESP_ERR_SLEEP_REJECT is an enum value, not a macro, in IDF 6.1.1; #ifdef cannot see
        // it. It means a wakeup source is already asserted, which is recoverable.
        if(error==ESP_ERR_SLEEP_REJECT && touch->armed && touch->port->low())continue;
        // 共享 INT 在挂载后被 TCA 锁存拉低时，EXT1 的 ANY_LOW 条件在入睡前就成立，IDF 会
        // 用 ESP_ERR_SLEEP_REJECT 立即返回。读口释放后重试即可。
        // A latched shared INT satisfies ANY_LOW before entry, so IDF returns
        // ESP_ERR_SLEEP_REJECT at once. Release the latch and retry.
        if(error==ESP_ERR_SLEEP_REJECT && gpio_enabled && reject_retries<2 && pn_board_wakekey_clear_pending()!=0){
            reject_retries++;
            continue;
        }
        if(error!=ESP_OK){last.error=error;media_uncertain("sleep-failed");wake_sources_close();ESP_LOGW(TAG,"Light sleep failed code=%d; caller retries while locked",(int)error);return false;}
        int64_t returned_at=esp_timer_get_time();last.successes++;reject_retries=0;
        if(returned_at>=sleep_at)last.sleep_call_us+=(uint64_t)(returned_at-sleep_at);
        cause=esp_sleep_get_wakeup_cause();
        // 共享 INT 唤醒先判 P1.7：电源键才退出浅睡；其它输入变化只记 WAKEKEY 并继续睡。
        // Classify P1.7 first on a shared-INT wake: only the power key leaves light sleep;
        // other input changes log WAKEKEY and go straight back to sleep without lighting the screen.
        int wakekey=pn_device_wakekey_handle_wake(cause);
        if(wakekey==1){woke=true;break;}
        // 连续4次不足20ms的GPIO/EXT1唤醒，冷却1秒；电源键仍每500ms复核。/ Four GPIO/EXT1 wakes shorter than 20 ms trigger a one-second cooldown; power keys remain checked every 500 ms.
        if((cause==ESP_SLEEP_WAKEUP_GPIO || cause==ESP_SLEEP_WAKEUP_EXT1) && !(touch->armed && touch->port->low()) && returned_at>=sleep_at && returned_at-sleep_at<20000){
            if(++short_wakes>=4){short_wakes=0;gpio_retry_at=now_ms()+1000;last.irq_cooldowns++;media_uncertain("irq-storm");}
        }else short_wakes=0;
#else
        // 诊断：以同周期延时代替浅睡，保留PMU复核与按键空闲判定。/ Diagnostic: a delay of the same period replaces light sleep, keeping PMU checks and key-idle rules.
        vTaskDelay(pdMS_TO_TICKS(wait_ms));cause=ESP_SLEEP_WAKEUP_TIMER;
#endif
        if(cause==ESP_SLEEP_WAKEUP_TIMER)timers++;else if(cause==ESP_SLEEP_WAKEUP_GPIO)gpios++;else other++;
        last.timer=timers;last.gpio=gpios;last.other=other;last.pending=pending;last.held=held;
        woke=true;
    }
    wake_sources_close();
    // KEY_DOWN可先唤醒，松开后才产生KEY_SHORT；完整消费这一按键周期，避免同一次按键再次锁屏。
    // KEY_DOWN can wake before KEY_SHORT arrives on release; consume the whole press so it cannot lock again.
    if(!wait_key_idle(800,false,NULL,&handoff_inputs)){ESP_LOGW(TAG,"Wake key not idle; staying locked until release");return false;}
    // 汇总只在退出睡眠时输出，不在500ms复核中增加日志或磁盘写入。/ Summarize only on leaving sleep, without logging or disk writes on the 500 ms checks.
    (void)timers;(void)gpios;(void)other;(void)pending;(void)held;
    ESP_LOGI(TAG,"Woken by %s light_sleep=%u timer=%u gpio=%u other=%u pending=%u held=%u pmu_irq=%u continuity=%s ioe_sample=%u ioe_before=%02x ioe_after=%02x",touch->accepted?touch->accepted:"power key",(unsigned)PN_LOCK_SLEEP,timers,gpios,other,pending,held,handoff_inputs.pmu_irqs,pn_device_sleep_media_reason(),(unsigned)handoff_inputs.failure_sample,(unsigned)handoff_inputs.failed_before,(unsigned)handoff_inputs.failed_after);return true;
}
bool pn_device_sleep_until_key(const pn_device_sleep_touch_t *source){
    last=(pn_device_sleep_stats_t){0};int64_t start=esp_timer_get_time();
#if defined(CONFIG_PM_ENABLE) && CONFIG_PM_ENABLE
    // 此锁只禁止SDK自动浅睡；显式esp_light_sleep_start仍可睡，避免两个owner覆盖同一唤醒源。/ This lock blocks only automatic sleep; explicit sleep remains available, preventing two owners from rewriting shared wake sources.
    esp_err_t guard_error=ESP_OK;
    if(!sleep_guard)guard_error=esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"pn-lock-wait",&sleep_guard);
    if(guard_error==ESP_OK)guard_error=esp_pm_lock_acquire(sleep_guard);
    if(guard_error!=ESP_OK){last.error=guard_error;last.outcome="sleep-guard";media_reason="sleep-guard";return false;}
#endif
    lock_touch_t touch={.port=source,.taps={.blocked=source && source->double_tap},
        .middle={.down=source && source->middle_hold,.cancelled=true,.key=-1}};
    bool key=sleep_until_key(&touch);
    if((touch.armed || touch.poll_only) && !source->irq(false))ESP_LOGW(TAG,"Touch wake IRQ restore failed");
    int64_t end=esp_timer_get_time();
#if defined(CONFIG_PM_ENABLE) && CONFIG_PM_ENABLE
    guard_error=esp_pm_lock_release(sleep_guard);
    if(guard_error!=ESP_OK){last.error=guard_error;ESP_LOGE(TAG,"Sleep guard release failed code=%d",(int)guard_error);}
#endif
    if(end>=start)last.elapsed_us=(uint64_t)(end-start);
    last.outcome=touch.accepted && key?touch.accepted:key?(last.successes?"key-after-sleep":"key-without-sleep"):pn_device_sleep_media_reason();
    ESP_LOGI(TAG,"Sleep result key=%u attempts=%u success=%u call_us=%llu elapsed_us=%llu timer_only=%u irq_cooldowns=%u error=%d outcome=%s",(unsigned)key,last.attempts,last.successes,(unsigned long long)last.sleep_call_us,(unsigned long long)last.elapsed_us,last.timer_only,last.irq_cooldowns,last.error,last.outcome);
    return key;
}
