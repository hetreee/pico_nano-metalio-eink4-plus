/* fca9555.c —— 上游 IO 扩展 API 的本机实现（映射到 TCA9555 驱动）*/
#include "fca9555.h"

#include "tca9555.h"

struct fca9555_dev {
    uint8_t addr;
};

static struct fca9555_dev s_ioe = { .addr = FCA9555_ADDR_DEFAULT };

fca9555_handle_t read_pico_fca9555(void) {
    return &s_ioe;
}

esp_err_t fca9555_read_reg(fca9555_handle_t h, uint8_t reg, uint8_t *value) {
    (void)h;
    if (!value) return ESP_ERR_INVALID_ARG;
    switch (reg) {
        case FCA9555_REG_IN0: return tca9555_read_input(0, value);
        case FCA9555_REG_IN1: return tca9555_read_input(1, value);
        case FCA9555_REG_OUT0: return tca9555_read_output(0, value);
        case FCA9555_REG_OUT1: return tca9555_read_output(1, value);
        case FCA9555_REG_CFG0: return tca9555_read_config(0, value);
        case FCA9555_REG_CFG1: return tca9555_read_config(1, value);
        default: return ESP_ERR_NOT_SUPPORTED;
    }
}

esp_err_t fca9555_write_reg(fca9555_handle_t h, uint8_t reg, uint8_t value) {
    (void)h;
    if (reg == FCA9555_REG_OUT0) return tca9555_write_output(0, value);
    if (reg == FCA9555_REG_OUT1) return tca9555_write_output(1, value);
    if (reg == FCA9555_REG_CFG0) return tca9555_set_config(0, value);
    if (reg == FCA9555_REG_CFG1) return tca9555_set_config(1, value);
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t fca9555_set_config(fca9555_handle_t h, int port, uint8_t value) {
    (void)h;
    /* 只改方向，不覆盖输出锁存：上游 sleep 路径保存的 OUT1 不能被 0xFF 抹掉。 */
    /* Direction only, never overwrite the output latch (the sleep path restores OUT1 later). */
    return tca9555_set_config(port, value);
}

esp_err_t fca9555_set_output(fca9555_handle_t h, int port, uint8_t value) {
    (void)h;
    return tca9555_write_output(port, value);
}
