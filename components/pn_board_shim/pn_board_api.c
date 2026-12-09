/* 自动生成：read_pico_* 板级原语桩（后续按需替换为真实实现） */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#include "read_pico.h"
#include "tca9555.h"

uint8_t read_pico_accel_map_aoi(uint8_t src) {
    (void)src;
    return 0;
}

esp_err_t read_pico_accel_read(sc7a20h_handle_t h, sc7a20h_sample_t* sample) {
    (void)h;
    (void)sample;
    return ESP_OK;
}

void read_pico_accel_to_device(sc7a20h_sample_t* sample) {
    (void)sample;
}

void read_pico_clear_ioe_int(void) {
    /* 空实现 */
}

esp_err_t read_pico_get_ioe_status(read_pico_status_t* status) {
    (void)status;
    return ESP_OK;
}

esp_err_t read_pico_get_ioe_status_full(read_pico_status_t* status) {
    (void)status;
    return ESP_OK;
}

esp_err_t read_pico_get_status(read_pico_status_t* status) {
    (void)status;
    return ESP_OK;
}

const read_pico_i2c_census_t* read_pico_i2c_census(void) {
    return NULL;
}

void read_pico_i2c_census_take(void) {
    /* 空实现 */
}

int read_pico_ioe_int_level(void) {
    return 0;
}

bool read_pico_rails_on(void) {
    /* 本机没有 SY7636A：电源轨是否仍在上电看 TPS65185 的 PWR_GOOD（TCA P0.7）。
     * 读失败按“仍在上电”处理，宁可晚睡一次，也不要在轨带电时停车。
     * This board has no SY7636A: rails-on is TPS65185 PWR_GOOD on TCA P0.7.
     * A failed read is treated as still-on, never as permission to park. */
    uint8_t p0 = 0;
    if (tca9555_read_input(0, &p0) != ESP_OK) return true;
    return (p0 & TCA_PIN_PWR_GOOD) != 0;
}


void read_pico_sensor_sleep(sc7a20h_handle_t h) {
    (void)h;
}

void read_pico_sensor_wake(sc7a20h_handle_t h) {
    (void)h;
}

esp_err_t read_pico_toggle_vcomctl(void) {
    return ESP_OK;
}

esp_err_t read_pico_touch_reset(void) {
    return ESP_OK;
}

esp_err_t read_pico_tp_rst(bool high) {
    (void)high;
    return ESP_OK;
}
