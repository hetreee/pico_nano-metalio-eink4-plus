/*
 * tca9555.c —— TCA9555 端口访问（I2C1：SDA=GPIO0, SCL=GPIO1）
 *
 * 迁移说明：ESP-IDF 6.1 不允许新旧 i2c 驱动混用（driver_ng CONFLICT），
 * 本文件已从旧版 driver/i2c 改为 driver/i2c_master，总线由 CloudZao
 * 的 shared_i2c_bus 统一持有。
 */
#include "tca9555.h"

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "shared_i2c_bus.h"

#define TAG "tca9555"

#define TCA_ADDR       0x20
#define TCA_REG_INPUT  0x00
#define TCA_REG_OUTPUT 0x02
#define TCA_REG_CONFIG 0x06
#define TCA_PORT       I2C_NUM_1
#define TCA_TIMEOUT_MS 50

static bool s_ready;

esp_err_t tca9555_init(void) {
    s_ready = true;
    return ESP_OK;
}

static esp_err_t with_device(esp_err_t (*fn)(i2c_master_dev_handle_t)) {
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    if (!shared_i2c_bus_lock(TCA_TIMEOUT_MS)) return ESP_ERR_TIMEOUT;

    i2c_master_dev_handle_t dev = NULL;
    esp_err_t err = shared_i2c_bus_device_locked(TCA_PORT, TCA_ADDR, &dev);
    if (err == ESP_OK && dev) err = fn(dev);
    else if (err == ESP_OK) err = ESP_ERR_INVALID_STATE;

    shared_i2c_bus_unlock();
    return err;
}

static uint8_t s_reg;
static uint8_t s_value;
static uint8_t s_read_value;

static esp_err_t do_write(i2c_master_dev_handle_t dev) {
    const uint8_t buf[2] = {s_reg, s_value};
    return i2c_master_transmit(dev, buf, sizeof buf, TCA_TIMEOUT_MS);
}

static esp_err_t do_read(i2c_master_dev_handle_t dev) {
    esp_err_t err = i2c_master_transmit(dev, &s_reg, 1, TCA_TIMEOUT_MS);
    if (err != ESP_OK) return err;
    return i2c_master_receive(dev, &s_read_value, 1, TCA_TIMEOUT_MS);
}

static esp_err_t write_reg(uint8_t reg, uint8_t value) {
    s_reg = reg;
    s_value = value;
    return with_device(do_write);
}

static esp_err_t read_reg(uint8_t reg, uint8_t *value) {
    if (!value) return ESP_ERR_INVALID_ARG;
    s_reg = reg;
    esp_err_t err = with_device(do_read);
    if (err == ESP_OK) *value = s_read_value;
    return err;
}

esp_err_t tca9555_read_input(int port, uint8_t *value) {
    if (!s_ready || !value) return ESP_ERR_INVALID_STATE;
    return read_reg((uint8_t)(TCA_REG_INPUT + port), value);
}

esp_err_t tca9555_write_output(int port, uint8_t value) {
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    return write_reg((uint8_t)(TCA_REG_OUTPUT + port), value);
}

esp_err_t tca9555_read_output(int port, uint8_t *value) {
    if (!s_ready || !value) return ESP_ERR_INVALID_STATE;
    return read_reg((uint8_t)(TCA_REG_OUTPUT + port), value);
}

esp_err_t tca9555_read_config(int port, uint8_t *value) {
    if (!s_ready || !value) return ESP_ERR_INVALID_STATE;
    return read_reg((uint8_t)(TCA_REG_CONFIG + port), value);
}

esp_err_t tca9555_set_config(int port, uint8_t config) {
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    return write_reg((uint8_t)(TCA_REG_CONFIG + port), config);
}

esp_err_t tca9555_configure(int port, uint8_t config, uint8_t output) {
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    esp_err_t err = write_reg((uint8_t)(TCA_REG_CONFIG + port), config);
    if (err != ESP_OK) return err;
    return write_reg((uint8_t)(TCA_REG_OUTPUT + port), output);
}

/* FCA9555 兼容转发（上游命名） */
#include "fca9555.h"

esp_err_t fca9555_read_input(fca9555_handle_t *h, uint16_t *value) {
    (void)h;
    uint8_t lo = 0, hi = 0;
    esp_err_t err = tca9555_read_input(0, &lo);
    if (err == ESP_OK) err = tca9555_read_input(1, &hi);
    if (value) *value = (uint16_t)(lo | ((uint16_t)hi << 8));
    return err;
}

esp_err_t fca9555_write_output(fca9555_handle_t *h, uint16_t value) {
    (void)h;
    esp_err_t err = tca9555_write_output(0, (uint8_t)(value & 0xFF));
    if (err == ESP_OK) err = tca9555_write_output(1, (uint8_t)(value >> 8));
    return err;
}

esp_err_t fca9555_configure(fca9555_handle_t *h, uint16_t config, uint16_t output) {
    (void)h;
    esp_err_t err = tca9555_configure(0, (uint8_t)(config & 0xFF), (uint8_t)(output & 0xFF));
    if (err == ESP_OK) err = tca9555_configure(1, (uint8_t)(config >> 8), (uint8_t)(output >> 8));
    return err;
}
