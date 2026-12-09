/*
 * board_epd_adapter.c — TPS65185 时序实现（只依赖 board_hal_t）
 */
#include "board_epd_adapter.h"

#include <string.h>

#include "board_cfg.h"
#include "board_hal.h"

static const board_hal_t *s_hal;

void board_hal_install(const board_hal_t *hal) { s_hal = hal; }
const board_hal_t *board_hal_get(void) { return s_hal; }

#define HAL_OK() (s_hal && s_hal->gpio_set && s_hal->i2c_write && s_hal->i2c_read && \
                  s_hal->delay_us && s_hal->delay_ms)
#define LOG(...) do { if (s_hal && s_hal->log) s_hal->log(__VA_ARGS__); } while (0)

static board_epd_status_t tps_write(uint8_t reg, uint8_t val) {
    uint8_t b[2] = {reg, val};
    return s_hal->i2c_write(BOARD_TPS_ADDR, b, 2) == 0 ? BOARD_EPD_OK : BOARD_EPD_E_I2C;
}

static board_epd_status_t tps_read(uint8_t reg, uint8_t *val) {
    return s_hal->i2c_read(BOARD_TPS_ADDR, reg, val, 1) == 0 ? BOARD_EPD_OK : BOARD_EPD_E_I2C;
}

/* ---------------- IO 扩展器 ---------------- */

static uint8_t s_addr = 0x20u;
static uint8_t s_shadow[2];

board_epd_status_t board_ioexp_init(uint8_t addr) {
    if (!HAL_OK()) return BOARD_EPD_E_HAL;
    s_addr = addr;
    /* 方向：P0 输出 0x3F / 输入 0xC0；P1 输出 0x1C / 输入 0xE3（官方值） */
    static const uint8_t cfg_dir[2] = {0x3Fu, 0x1Cu};
    static const uint8_t cfg_inv[2] = {0xC0u, 0xE3u};
    for (uint8_t port = 0; port < 2; port++) {
        uint8_t b[2] = {(uint8_t)(0x06u + port * 2u), cfg_dir[port]};   /* 0x06/0x08 配置口 */
        if (s_hal->i2c_write(s_addr, b, 2) != 0) return BOARD_EPD_E_I2C;
        (void)cfg_inv;  /* 极性寄存器（0x04/0x05）官方保持默认，这里不写 */
    }
    s_shadow[0] = BOARD_IO_P0_INIT;
    s_shadow[1] = BOARD_IO_P1_INIT;
    for (uint8_t port = 0; port < 2; port++) {
        uint8_t b[2] = {(uint8_t)(0x02u + port * 2u), s_shadow[port]};  /* 0x02/0x04 输出口 */
        if (s_hal->i2c_write(s_addr, b, 2) != 0) return BOARD_EPD_E_I2C;
    }
    return BOARD_EPD_OK;
}

board_epd_status_t board_ioexp_set(int bit, int level) {
    if (!HAL_OK() || bit < 0 || bit > 15) return BOARD_EPD_E_PARAM;
    uint8_t port = (uint8_t)(bit >> 3);
    uint8_t mask = (uint8_t)(1u << (bit & 7));
    if (level) s_shadow[port] |= mask;
    else s_shadow[port] &= (uint8_t)~mask;
    uint8_t b[2] = {(uint8_t)(0x02u + port * 2u), s_shadow[port]};
    return s_hal->i2c_write(s_addr, b, 2) == 0 ? BOARD_EPD_OK : BOARD_EPD_E_I2C;
}

int board_epd_pwr_good(void) {
    if (!HAL_OK()) return 0;
    /* P0 输入寄存器 0x00 */
    uint8_t v = 0;
    if (s_hal->i2c_read(s_addr, 0x00u, &v, 1) != 0) return 0;
    return (v >> (BOARD_IO_PWR_GOOD & 7)) & 1;
}

/* ---------------- VCOM / REVID ---------------- */

board_epd_status_t board_epd_set_vcom(int vcom_mv) {
    if (!HAL_OK()) return BOARD_EPD_E_HAL;
    int mv = vcom_mv < 0 ? -vcom_mv : vcom_mv;      /* 取绝对值：面板极性由硬件定 */
    if (mv < 1000 || mv > 3000) return BOARD_EPD_E_PARAM;
    unsigned code = (unsigned)(mv / 10);             /* 10mV 步进 */
    board_epd_status_t st = tps_write(TPS_REG_VCOM2, (uint8_t)((code >> 8) & 0x01u));
    if (st != BOARD_EPD_OK) return st;
    return tps_write(TPS_REG_VCOM1, (uint8_t)(code & 0xFFu));
}

board_epd_status_t board_epd_read_revid(uint8_t *out) {
    if (!HAL_OK() || !out) return BOARD_EPD_E_HAL;
    return tps_read(TPS_REG_REVID, out);
}

/* ---------------- 上电 / 掉电 ---------------- */

board_epd_status_t board_epd_power_on(int vcom_mv) {
    if (!HAL_OK()) return BOARD_EPD_E_HAL;

    /* STANDBY：PWRUP=0、VCOM_CTRL=0、WAKEUP=1 */
    (void)board_ioexp_set(BOARD_IO_PWRUP, 0);
    (void)board_ioexp_set(BOARD_IO_VCOM_CTRL, 0);
    (void)board_ioexp_set(BOARD_IO_WAKEUP, 1);
    s_hal->delay_us(BOARD_TPS_WAKEUP_DELAY_US);

    uint8_t revid = 0;
    if (tps_read(TPS_REG_REVID, &revid) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;
    LOG("TPS65185 REVID(0)=0x%02X", revid);

    if (tps_write(TPS_REG_UPSEQ0, TPS_UPSEQ0_VAL) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;
    if (tps_write(TPS_REG_UPSEQ1, TPS_UPSEQ1_VAL) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;

    /* PWRUP 与 VCOM_CTRL 同时拉高（上升沿启动升压） */
    (void)board_ioexp_set(BOARD_IO_PWRUP, 1);
    (void)board_ioexp_set(BOARD_IO_VCOM_CTRL, 1);

    /* 等 PWR_GOOD，≤200ms */
    int waited = 0;
    while (!board_epd_pwr_good()) {
        if (waited >= BOARD_TPS_PWRGOOD_TIMEOUT_MS) return BOARD_EPD_E_PWRGOOD;
        s_hal->delay_ms(1);
        waited++;
    }

    if (tps_write(TPS_REG_ENABLE, TPS_ENABLE_VAL) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;
    if (board_epd_set_vcom(vcom_mv) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;

    uint8_t pg = 0;
    if (tps_read(TPS_REG_PG, &pg) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;
    if ((pg & TPS_PG_MASK) != TPS_PG_OK) return BOARD_EPD_E_PG;

    /* XOE 拉高：允许输出 */
    if (s_hal->gpio_set(BOARD_EPD_XOE, 0) != 0) return BOARD_EPD_E_HAL;  /* 低有效 → 0 开 */
    LOG("TPS PowerOn ok vcom=%dmV pg=0x%02X", vcom_mv, pg);
    return BOARD_EPD_OK;
}

board_epd_status_t board_epd_power_off(void) {
    if (!HAL_OK()) return BOARD_EPD_E_HAL;

    /* 1) XOE 先拉低（高有效关断） */
    (void)s_hal->gpio_set(BOARD_EPD_XOE, 1);
    /* 2) ≥12us 后才能撤 VPOS/VNEG */
    s_hal->delay_us(BOARD_TPS_XOE_OFF_LEAD_US);

    (void)board_ioexp_set(BOARD_IO_PWRUP, 0);
    (void)board_ioexp_set(BOARD_IO_VCOM_CTRL, 0);
    s_hal->delay_ms(1);
    (void)board_ioexp_set(BOARD_IO_WAKEUP, 0);
    return BOARD_EPD_OK;
}

board_epd_status_t board_epd_power_standby(void) {
    board_epd_status_t st = board_epd_power_off();
    if (st != BOARD_EPD_OK) return st;
    s_hal->delay_ms(50);
    (void)board_ioexp_set(BOARD_IO_WAKEUP, 0);
    s_hal->delay_ms(120);
    return BOARD_EPD_OK;
}

/* ---------------- 身份自检 ---------------- */

board_epd_status_t board_epd_identify(int vcom_mv) {
    if (!HAL_OK()) return BOARD_EPD_E_HAL;

    /* 一句日志定板型 —— 换板/换屏时最先看的就是它 */
    LOG("EPDiy init %s %dPin VCOM=%dmV", BOARD_PANEL_NAME, BOARD_PANEL_PINS, vcom_mv);

    if (board_ioexp_init(BOARD_IOEXP_ADDR) != BOARD_EPD_OK) return BOARD_EPD_E_I2C;

    int last = BOARD_EPD_E_HAL;
    for (int attempt = 0; attempt < 4; attempt++) {   /* 官方：整轮重试 3 次 + 首次 */
        last = board_epd_power_on(vcom_mv);
        if (last == BOARD_EPD_OK) {
            uint8_t revid = 0;
            (void)board_epd_read_revid(&revid);
            LOG("panel=%s native=%dx%d bus=%dbit@%dMHz vcom=%dmV revid=0x%02X",
                BOARD_PANEL_NAME, BOARD_PANEL_W, BOARD_PANEL_H,
                BOARD_BUS_WIDTH, BOARD_BUS_SPEED_MHZ, vcom_mv, revid);
            (void)board_epd_power_off();
            return BOARD_EPD_OK;
        }
        LOG("power_on attempt %d failed (%d)", attempt + 1, (int)last);
        s_hal->delay_ms(100);
    }
    return (board_epd_status_t)last;
}
