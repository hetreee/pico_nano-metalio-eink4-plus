/*
 * board_epd_adapter.h — TPS65185 电源时序 + 面板身份
 *
 * 时序来源：CloudZao/Metalio-E-INK4-Plus 的 epd_board_adapter.c（逐条对应），
 *          以及面板 E0470A14-AF 的 12us 约束（XOE 先低，再撤 VPOS/VNEG）。
 * 真机实测：VCOM=-1290mV、REVID=0x65、PWR_GOOD @0ms。
 *
 * ⚠ TPS65185 寄存器号以 TI 手册为准；本文件把"官方写过的值"固化为宏，
 *   寄存器地址集中在此，便于对照手册一次性核对。
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- TPS65185 寄存器（地址待按 TI 手册最终核对；值来自官方写序） ---- */
#define TPS_REG_REVID    0x00u
#define TPS_REG_ENABLE   0x01u
#define TPS_REG_VCOM1    0x03u   /* VCOM 低字节 */
#define TPS_REG_VCOM2    0x04u   /* VCOM 高字节(bit0) */
#define TPS_REG_UPSEQ0   0x09u
#define TPS_REG_UPSEQ1   0x0Au
#define TPS_REG_PG       0x0Fu   /* 电源就绪 */

#define TPS_UPSEQ0_VAL   0xE4u
#define TPS_UPSEQ1_VAL   0x55u
#define TPS_ENABLE_VAL   0x3Fu
#define TPS_PG_MASK      0xFAu
#define TPS_PG_OK        0xFAu   /* (PG & MASK) == OK */

typedef enum {
    BOARD_EPD_OK = 0,
    BOARD_EPD_E_HAL = -1,      /* HAL 未注册 */
    BOARD_EPD_E_I2C = -2,      /* I2C 失败 */
    BOARD_EPD_E_PWRGOOD = -3,  /* PWR_GOOD 超时 */
    BOARD_EPD_E_PG = -4,       /* 电源轨未就绪 */
    BOARD_EPD_E_PARAM = -5,
} board_epd_status_t;

/// 初始化 IO 扩展器（TCA9555）：输出掩码与初值（P0=0x20、P1=0x14）。
board_epd_status_t board_ioexp_init(uint8_t addr);

/// 设置 IO 扩展器某一位（bit 编号见 board_cfg.h）。
board_epd_status_t board_ioexp_set(int bit, int level);

/// 读 PWR_GOOD（P0.7）。
int board_epd_pwr_good(void);

/// 上电：STANDBY→WAKEUP→UPSEQ→PWRUP→PWR_GOOD(≤200ms)→ENABLE→VCOM→PG→XOE↑
board_epd_status_t board_epd_power_on(int vcom_mv);

/// 掉电：XOE↓ → 等 ≥12us → 撤 PWRUP/VCOM → 1ms → WAKEUP↓
board_epd_status_t board_epd_power_off(void);

/// 深度睡眠前的掉电序列（与 power_off 相同，额外把 WAKEUP 保持低）。
board_epd_status_t board_epd_power_standby(void);

/// 写 VCOM（单位 mV，负值表示面板极性；内部按 10mV 步进编码）。
board_epd_status_t board_epd_set_vcom(int vcom_mv);

/// 读 REVID（用于确认芯片在位）。
board_epd_status_t board_epd_read_revid(uint8_t *out);

/**
 * 面板身份 + 电源自检：上电一次、读 REVID/PG、打印身份，再掉电。
 * 打印示例：`EPDiy init E0470A14-AF 34Pin VCOM=-1290mV`
 * 这是移植后"一眼确认板型/电压"的唯一日志，务必保留。
 */
board_epd_status_t board_epd_identify(int vcom_mv);

#ifdef __cplusplus
}
#endif
