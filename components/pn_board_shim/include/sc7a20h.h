/* sc7a20h.h — 上游 IMU 头的本机占位（本机不接 IMU） */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct { int dummy; } sc7a20h_handle_t;

typedef struct {
    int16_t x_mg;
    int16_t y_mg;
    int16_t z_mg;
} sc7a20h_sample_t;
