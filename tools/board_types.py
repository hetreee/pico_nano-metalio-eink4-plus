"""board_types.py — 补齐上游外设类型垫片 + Kconfig"""
import os

BASE = r"D:\deepseek\pn_port\components\pn_board_shim"
INC = os.path.join(BASE, "include")

files = {
    "fca9555.h": '''/*
 * fca9555.h — 上游 IO 扩展芯片头的本机等价物（对应 TCA9555）
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

typedef struct {
    i2c_master_dev_handle_t dev;
    uint16_t output;
    uint16_t config;
    uint16_t invert;
} fca9555_handle_t;

esp_err_t fca9555_read_input(fca9555_handle_t *h, uint16_t *value);
esp_err_t fca9555_write_output(fca9555_handle_t *h, uint16_t value);
esp_err_t fca9555_configure(fca9555_handle_t *h, uint16_t config, uint16_t output);
''',

    "sy7636a.h": '''/*
 * sy7636a.h — 上游 PMIC 头的本机等价物（对应 TPS65185）
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

typedef struct {
    i2c_master_dev_handle_t dev;
} sy7636a_handle_t;

typedef struct {
    uint8_t rev_id;
    uint8_t enable;
    uint8_t int1;
    uint8_t int2;
    bool power_good;
} sy7636a_status_t;

esp_err_t sy7636a_probe(sy7636a_handle_t *h);
''',

    "Kconfig": '''config READ_PICO_I2C_PORT
    int "I2C port"
    default 1

config READ_PICO_I2C_FREQ_HZ
    int "I2C frequency"
    default 100000

config READ_PICO_IOE_INT_GPIO
    int "IO expander INT GPIO"
    default 2

config READ_PICO_TP_INT_GPIO
    int "Touch INT GPIO"
    default 5
''',
}

for name, body in files.items():
    path = os.path.join(INC if name.endswith(".h") else BASE, name)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(body)
    print("wrote", name)
