/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * device_wakekey.c — 共享 INT 唤醒后判定电源键，非电源键继续入睡。
 *
 * 中文：TCA9555 INT#（GPIO2）是开漏线与，电源键 P1.7、音量键、充电与加速度计
 * 任一变化都会拉低。浅睡醒来后立刻读 P1.7：低=电源键，交回产品层解锁；高=其它
 * 输入变化，只记日志并继续入睡，不恢复显示、不点亮屏幕。读取前恢复共享 I2C，
 * 读失败时退回复位总线；分类失败按“非电源键”处理，宁可多睡一次也不误点亮。
 *
 * English: TCA9555 INT# (GPIO2) is an open-drain wired-OR; the power key P1.7, the
 * volume keys, charger and accelerometer can all pull it low. After a light-sleep
 * wake, read P1.7 immediately: low = power key, hand back for unlock; high = another
 * input change, log it and go back to sleep without restoring the display or lighting
 * the screen. Restore shared I2C before the read and reset the bus on failure. A failed
 * classification is treated as non-key: sleeping once more is better than a false wake.
 */
#include "device_wakekey.h"

#include "esp_log.h"
#include "esp_timer.h"

#include "pn_wakekey.h"
#include "read_pico_board.h"
#include "read_pico_pmu.h"

#define TAG "WAKEKEY"

static bool s_announced;
static unsigned s_nonkey;

static const char *cause_name(esp_sleep_wakeup_cause_t cause) {
    switch (cause) {
        case ESP_SLEEP_WAKEUP_EXT1:
            return "ext1";
        case ESP_SLEEP_WAKEUP_GPIO:
            return "gpio";
        default:
            return "other";
    }
}

bool pn_device_wakekey_arm(void) {
    const esp_err_t err = pn_board_wakekey_arm();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "src=tca-int action=no-sleep arm=failed err=%s", esp_err_to_name(err));
        return false;
    }
    if (!s_announced) {
        s_announced = true;
        ESP_LOGI(TAG, "src=tca-int gpio=%d method=%s action=arm", (int)READ_PICO_IOE_INT_GPIO,
                 pn_board_wakekey_method());
    }
    return true;
}

void pn_device_wakekey_disarm(void) {
    pn_board_wakekey_disarm();
}

int pn_device_wakekey_handle_wake(esp_sleep_wakeup_cause_t cause) {
    if (cause != ESP_SLEEP_WAKEUP_EXT1 && cause != ESP_SLEEP_WAKEUP_GPIO) {
        return -1;
    }

    // EXT1 睡眠会把 GPIO2 焊盘路由到 RTC，先恢复普通数字输入再读电平。
    // EXT1 routes the GPIO2 pad to RTC; restore the digital input before sampling the level.
    (void)pn_board_wakekey_restore_pin();
    const bool int_low = pn_board_wakekey_int_low();

    if (cause == ESP_SLEEP_WAKEUP_GPIO && !int_low) {
        // 普通 GPIO 唤醒也可能来自触摸；只有 PMU 已锁存的新按键才算共享 INT 电源键。
        // A plain GPIO wake can be touch; only a PMU-latched new key counts as the shared-INT key.
        if (read_pico_pmu_take_key_wakeup()) {
            ESP_LOGI(TAG, "src=tca-int key=1 action=wake cause=%s latched=pmu", cause_name(cause));
            return 1;
        }
        return -1;
    }

    // INT# 仍被拉低：恢复共享 I2C 后立刻读 P1.7（此时按键通常仍按住）。/ INT# still low: restore I2C and read P1.7 immediately.
    const esp_err_t bus = pn_board_wakekey_bus_ready();
    if (bus != ESP_OK) {
        s_nonkey++;
        ESP_LOGW(TAG, "src=tca-int key=-1 action=continue-sleep cause=%s bus=%s nonkey=%u", cause_name(cause),
                 esp_err_to_name(bus), s_nonkey);
        return 0;
    }

    const int key = pn_board_wakekey_power_key();
    if (key == 1) {
        ESP_LOGI(TAG, "src=tca-int key=1 action=wake cause=%s", cause_name(cause));
        return 1;
    }
    // 读口时按键可能已经松开：PMU 的 25 ms 去抖锁存仍是“新按键”的证据。
    // The key may already be released by the read; the PMU's 25 ms debounce latch still proves a new key.
    if (read_pico_pmu_take_key_wakeup()) {
        ESP_LOGI(TAG, "src=tca-int key=1 action=wake cause=%s latched=pmu", cause_name(cause));
        return 1;
    }
    if (key == 0) {
        s_nonkey++;
        ESP_LOGI(TAG, "src=tca-int key=0 action=continue-sleep cause=%s nonkey=%u t_ms=%lld", cause_name(cause),
                 s_nonkey, (long long)(esp_timer_get_time() / 1000));
        return 0;
    }

    // P1.7 读取失败：无法证明是电源键，按非电源键继续睡，绝不误点亮。
    // P1.7 read failed: cannot prove the power key, so keep sleeping rather than lighting up falsely.
    s_nonkey++;
    ESP_LOGW(TAG, "src=tca-int key=-1 action=continue-sleep cause=%s read=failed nonkey=%u", cause_name(cause),
             s_nonkey);
    return 0;
}
