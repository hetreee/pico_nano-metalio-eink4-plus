/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：YX6016N 双路前光 LEDC 驱动。移植官方 frontlight.cc：低速模式定时器 0、
 *       冷光通道 0 / 暖光通道 1、10 位分辨率、20 kHz；各通道按 0–100% 逻辑亮度换算
 *       到 BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT 封顶的占空比。
 * English: YX6016N dual-channel frontlight LEDC driver ported from the vendor
 *         frontlight.cc: low-speed timer 0, cool channel 0 / warm channel 1,
 *         10-bit resolution at 20 kHz; each channel maps logical 0-100% onto a
 *         duty capped by BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT.
 */
#include "pn_frontlight.h"

#include "config.h"
#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"

#define TAG "pn_frontlight"

#define FL_LEDC_MODE LEDC_LOW_SPEED_MODE
#define FL_LEDC_TIMER LEDC_TIMER_0
#define FL_CH_COOL LEDC_CHANNEL_0
#define FL_CH_WARM LEDC_CHANNEL_1
#define FL_LEDC_RES LEDC_TIMER_10_BIT
#define FL_DUTY_MAX 1023u
#define FL_FREQ_HZ 20000u

_Static_assert(BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT >= 0 &&
                   BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT <= 100,
               "frontlight output cap must be a percentage from 0 to 100");

static bool s_ready;      ///< LEDC 已配置 / LEDC configured
static bool s_suspended;  ///< 锁屏/待机期间关闭物理输出 / Physical output muted for lock/standby
static uint8_t s_cool;    ///< 目标冷光亮度 / Target cool brightness
static uint8_t s_warm;    ///< 目标暖光亮度 / Target warm brightness
static uint8_t s_out_cool;  ///< 当前物理输出 / Current physical output
static uint8_t s_out_warm;  ///< 当前物理输出 / Current physical output

/// 逻辑亮度百分比换算占空比：100% 对应板级上限，例如上限 10% 时 1023。
/// Map a logical brightness percentage onto duty; 100% equals the board cap
/// (for example 1023 when the cap is 10%).
static uint32_t duty_of(uint8_t percent) {
    return (uint32_t)((FL_DUTY_MAX * (uint32_t)percent *
                       (uint32_t)BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT) /
                      10000u);
}

/// 写入两路占空比，仅在实际输出变化时打印 FLDBG。
/// Write both duties and log FLDBG only when the physical output changes.
static void output(uint8_t cool, uint8_t warm) {
    if (!s_ready) {
        return;
    }
    if (cool == s_out_cool && warm == s_out_warm) {
        return;
    }
    ledc_set_duty(FL_LEDC_MODE, FL_CH_COOL, duty_of(cool));
    ledc_update_duty(FL_LEDC_MODE, FL_CH_COOL);
    ledc_set_duty(FL_LEDC_MODE, FL_CH_WARM, duty_of(warm));
    ledc_update_duty(FL_LEDC_MODE, FL_CH_WARM);
    s_out_cool = cool;
    s_out_warm = warm;
    ESP_LOGI(TAG, "FLDBG: cool=%d warm=%d", (int)cool, (int)warm);
}

bool pn_frontlight_init(void) {
    if (s_ready) {
        return true;
    }
    if (FL_COOL_PIN == GPIO_NUM_NC || FL_WARM_PIN == GPIO_NUM_NC ||
        FL_COOL_PIN == FL_WARM_PIN) {
        ESP_LOGE(TAG, "invalid pins cool=%d warm=%d", (int)FL_COOL_PIN, (int)FL_WARM_PIN);
        return false;
    }

    const ledc_timer_config_t timer = {
        .speed_mode = FL_LEDC_MODE,
        .duty_resolution = FL_LEDC_RES,
        .timer_num = FL_LEDC_TIMER,
        .freq_hz = FL_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_timer_config failed: %s", esp_err_to_name(err));
        return false;
    }

    ledc_channel_config_t channel = {
        .gpio_num = FL_COOL_PIN,
        .speed_mode = FL_LEDC_MODE,
        .channel = FL_CH_COOL,
        .timer_sel = FL_LEDC_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    err = ledc_channel_config(&channel);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "cool channel config failed: %s", esp_err_to_name(err));
        return false;
    }
    channel.gpio_num = FL_WARM_PIN;
    channel.channel = FL_CH_WARM;
    err = ledc_channel_config(&channel);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "warm channel config failed: %s", esp_err_to_name(err));
        ledc_stop(FL_LEDC_MODE, FL_CH_COOL, 0);
        return false;
    }

    s_cool = 0;
    s_warm = 0;
    s_out_cool = 0;
    s_out_warm = 0;
    s_suspended = false;
    s_ready = true;
    ESP_LOGI(TAG, "init ok cool=%d warm=%d freq=%u max=%d%%", (int)FL_COOL_PIN,
             (int)FL_WARM_PIN, (unsigned)FL_FREQ_HZ, BOARD_FRONTLIGHT_MAX_OUTPUT_PERCENT);
    return true;
}

bool pn_frontlight_ready(void) {
    return s_ready;
}

void pn_frontlight_set(uint8_t cool_percent, uint8_t warm_percent) {
    if (cool_percent > 100u) {
        cool_percent = 100u;
    }
    if (warm_percent > 100u) {
        warm_percent = 100u;
    }
    s_cool = cool_percent;
    s_warm = warm_percent;
    output(s_suspended ? 0u : s_cool, s_suspended ? 0u : s_warm);
}

void pn_frontlight_get(uint8_t *cool_percent, uint8_t *warm_percent) {
    if (cool_percent) {
        *cool_percent = s_cool;
    }
    if (warm_percent) {
        *warm_percent = s_warm;
    }
}

void pn_frontlight_suspend(void) {
    if (s_suspended) {
        return;
    }
    s_suspended = true;
    output(0, 0);
}

void pn_frontlight_resume(void) {
    if (!s_suspended) {
        return;
    }
    s_suspended = false;
    output(s_cool, s_warm);
}
