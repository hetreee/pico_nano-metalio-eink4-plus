/*
 * cst836u.h — 上游触摸芯片头的本机等价物（对应 FT6336U）
 *
 * cst836u_handle_t 必须是指针类型：上层以 handle 直接传参，
 * 结构体值无法隐式转换为指针。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#define CST836U_MAX_POINTS 10

typedef struct cst836u_dev *cst836u_handle_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t  id;
    uint8_t  event;
    bool     active;
} cst836u_point_t;

typedef struct {
    uint16_t         x;
    uint16_t         y;
    uint8_t          count;
    bool             touched;
    cst836u_point_t  points[CST836U_MAX_POINTS];
} cst836u_touch_t;

esp_err_t cst836u_read(cst836u_handle_t handle, cst836u_touch_t *out);

/// 与上游一致的电源模式（本机映射到 FT6336U 的 monitor/sleep 寄存器）
typedef enum {
    CST836U_MODE_ACTIVE = 0,
    CST836U_MODE_MONITOR = 1,
    CST836U_MODE_DEEPSLEEP = 2,
} cst836u_mode_t;

typedef struct {
    uint16_t chip_id;
    uint8_t  version;
} cst836u_info_t;

esp_err_t cst836u_set_mode(cst836u_handle_t handle, cst836u_mode_t mode);
esp_err_t cst836u_wake(cst836u_handle_t handle);
esp_err_t cst836u_get_info(cst836u_handle_t handle, cst836u_info_t *info);
