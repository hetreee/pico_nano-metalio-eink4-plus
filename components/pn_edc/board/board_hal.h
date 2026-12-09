/*
 * board_hal.h — 板级 HAL 抽象（不依赖 ESP-IDF，便于主机侧编译与移植）
 *
 * 集成时由 ESP-IDF 侧实现这几个函数并注册；适配层只调这里。
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* GPIO */
    int (*gpio_set)(int pin, int level);
    int (*gpio_get)(int pin);
    /* 共享 I2C（7 位地址） */
    int (*i2c_write)(uint8_t addr, const uint8_t *buf, size_t len);
    int (*i2c_read)(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len);
    /* 延时 */
    void (*delay_us)(uint32_t us);
    void (*delay_ms)(uint32_t ms);
    /* 日志（可为 NULL；格式同 printf） */
    int (*log)(const char *fmt, ...);
    /* 毫秒时钟（用于超时与耗时统计，可为 NULL） */
    uint32_t (*now_ms)(void);
} board_hal_t;

/// 注册 HAL；之后 board_* 接口才可用。
void board_hal_install(const board_hal_t *hal);
const board_hal_t *board_hal_get(void);

#ifdef __cplusplus
}
#endif
