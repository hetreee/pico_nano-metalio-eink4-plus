/*
 * tca9555.h — 本机 IO 扩展（TCA9555）：端口读写的最小封装
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

/* 引脚分配（本机硬件，勿改） */
#define TCA_PIN_VCOM_CTRL 0x01u  /* P0.0 */
#define TCA_PIN_PWRUP     0x02u  /* P0.1 */
#define TCA_PIN_WAKEUP    0x04u  /* P0.2 */
#define TCA_PIN_PWR_GOOD  0x80u  /* P0.7 */
#define TCA_PIN_TP_RST    0x04u  /* P1.2 */

esp_err_t tca9555_init(void);
esp_err_t tca9555_read_input(int port, uint8_t *value);
esp_err_t tca9555_write_output(int port, uint8_t value);
/// 读输出锁存（0x02/0x03），不改变引脚方向或锁存。/ Read the output latch (0x02/0x03) without touching direction or latch.
esp_err_t tca9555_read_output(int port, uint8_t *value);
/// 读方向寄存器（0x06/0x07），不改变输出锁存。/ Read the configuration register (0x06/0x07) without touching the output latch.
esp_err_t tca9555_read_config(int port, uint8_t *value);
/// 只写方向寄存器，保留输出锁存（不要用 tca9555_configure 的 0xFF 覆盖输出）。/ Write only the configuration register, preserving the output latch.
esp_err_t tca9555_set_config(int port, uint8_t config);
esp_err_t tca9555_configure(int port, uint8_t config, uint8_t output);
