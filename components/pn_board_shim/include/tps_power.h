/* tps_power.h — TPS65185 上电/掉电/VCOM（本机时序） */
#pragma once

#include <stdbool.h>

#include "esp_err.h"

esp_err_t tps_power_on(void);
void      tps_power_off(void);
esp_err_t tps_power_set_vcom(unsigned mv);
bool      tps_power_ok(void);
