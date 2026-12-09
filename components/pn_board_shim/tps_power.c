/*
 * tps_power.c — TPS65185 上电 12 步（依据 epd_board_adapter.c 已验证时序）
 */
#include "tps_power.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

#include "tca9555.h"
#include "tps65185.h"

#define TAG "tps_power"

#define TPS_PORT           I2C_NUM_1
#define WAKEUP_DELAY_US    4000
#define PWRGOOD_TIMEOUT_MS 200
#define VCOM_MV_DEFAULT    1500u

#define REG_UPSEQ0  0x03
#define REG_UPSEQ1  0x04
#define REG_ENABLE  0x09
#define REG_REVID   0x0B

static bool s_ok;
static unsigned s_vcom_mv = VCOM_MV_DEFAULT;

/* P0 输出口当前值（VCOM_CTRL / PWRUP / WAKEUP） */
static uint8_t s_p0_out;

static esp_err_t set_p0(uint8_t bits, uint8_t level) {
    s_p0_out = (uint8_t)((s_p0_out & ~bits) | (bits & level));
    return tca9555_write_output(0, s_p0_out);
}

esp_err_t tps_power_on(void) {
    s_ok = false;

    esp_err_t err = tca9555_init();
    if (err != ESP_OK) return err;

    /* P0.7 为上电正常输入，其余为输出 */
    err = tca9555_configure(0, TCA_PIN_PWR_GOOD, 0x00);
    if (err != ESP_OK) return err;

    /* 1) PWRUP 低 + WAKEUP 高 */
    err = set_p0(0xFF, TCA_PIN_WAKEUP);
    if (err != ESP_OK) return err;
    esp_rom_delay_us(WAKEUP_DELAY_US);

    /* 2) 探测 */
    if (tps_probe(TPS_PORT) != ESP_OK) return ESP_FAIL;

    uint8_t revid = 0;
    if (tps_read_register_ex(TPS_PORT, REG_REVID, &revid) != ESP_OK) return ESP_FAIL;

    /* 3) 升压时序 */
    if (tps_write_register(TPS_PORT, REG_UPSEQ0, 0xE4) != ESP_OK) return ESP_FAIL;
    if (tps_write_register(TPS_PORT, REG_UPSEQ1, 0x55) != ESP_OK) return ESP_FAIL;

    /* 4) PWRUP + VCOM_CTRL 拉高 */
    err = set_p0(0xFF, TCA_PIN_WAKEUP | TCA_PIN_PWRUP | TCA_PIN_VCOM_CTRL);
    if (err != ESP_OK) return err;

    /* 5) 等 PWR_GOOD */
    bool good = false;
    const int64_t deadline = esp_timer_get_time() + (int64_t)PWRGOOD_TIMEOUT_MS * 1000;
    while (esp_timer_get_time() < deadline) {
        uint8_t p0 = 0;
        if (tca9555_read_input(0, &p0) == ESP_OK && (p0 & TCA_PIN_PWR_GOOD)) { good = true; break; }
        vTaskDelay(1);
    }
    if (!good) {
        ESP_LOGE(TAG, "PWR_GOOD timeout revid=0x%02X", revid);
        return ESP_FAIL;
    }

    /* 6) 使能轨 + 写 VCOM */
    if (tps_write_register(TPS_PORT, REG_ENABLE, 0x3F) != ESP_OK) return ESP_FAIL;
    const unsigned value = s_vcom_mv / 10u;
    if (tps_write_register(TPS_PORT, 4, (uint8_t)((value & 0x100u) >> 8)) != ESP_OK) return ESP_FAIL;
    if (tps_write_register(TPS_PORT, 3, (uint8_t)(value & 0xFFu)) != ESP_OK) return ESP_FAIL;

    s_ok = true;
    ESP_LOGI(TAG, "power on ok vcom=%umV", s_vcom_mv);
    return ESP_OK;
}

void tps_power_off(void) {
    s_ok = false;
    (void)set_p0(0xFF, 0);
}

esp_err_t tps_power_set_vcom(unsigned mv) {
    s_vcom_mv = mv;
    if (!s_ok) return ESP_OK;
    const unsigned value = mv / 10u;
    esp_err_t err = tps_write_register(TPS_PORT, 4, (uint8_t)((value & 0x100u) >> 8));
    if (err == ESP_OK) err = tps_write_register(TPS_PORT, 3, (uint8_t)(value & 0xFFu));
    return err;
}

bool tps_power_ok(void) { return s_ok; }
