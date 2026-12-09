/* fca9555.h —— 上游 IO 扩展头（本机实现转发到 TCA9555/PCA9555）*/
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* PCA9555 寄存器编号（FCA9555 兼容） */
#define FCA9555_REG_IN0  0x00
#define FCA9555_REG_IN1  0x01
#define FCA9555_REG_OUT0 0x02
#define FCA9555_REG_OUT1 0x03
#define FCA9555_REG_CFG0 0x06
#define FCA9555_REG_CFG1 0x07

#define FCA9555_ADDR_DEFAULT 0x24

typedef struct fca9555_dev *fca9555_handle_t;

esp_err_t fca9555_read_reg(fca9555_handle_t h, uint8_t reg, uint8_t *value);
esp_err_t fca9555_write_reg(fca9555_handle_t h, uint8_t reg, uint8_t value);
esp_err_t fca9555_set_config(fca9555_handle_t h, int port, uint8_t value);
esp_err_t fca9555_set_output(fca9555_handle_t h, int port, uint8_t value);
