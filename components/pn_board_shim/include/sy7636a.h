/*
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
