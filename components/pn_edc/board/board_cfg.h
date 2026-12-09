/*
 * board_cfg.h — 目标板（Metalio E-INK 4 Plus / E0470A14-AF）引脚与器件常量
 *
 * 来源：CloudZao/Metalio-E-INK4-Plus main/boards/metalio-e-ink4-plus/config.h
 *       + 官方参数页（2026-12-02 核对）；真机日志已交叉验证 VCOM / PSRAM / SD。
 *
 * 注意：本文件只描述"接线事实"，不含任何 ESP-IDF 头文件，可在主机侧编译。
 */
#pragma once

/* ---------------- 面板 ---------------- */
#define BOARD_PANEL_NAME      "E0470A14-AF"
#define BOARD_PANEL_PINS      34
#define BOARD_PANEL_W         1216      /* 原生横屏宽（列数） */
#define BOARD_PANEL_H         684       /* 原生横屏高（行数） */
#define BOARD_UI_W            684       /* 逻辑竖屏 */
#define BOARD_UI_H            1216
#define BOARD_INSET           2         /* 四边内缩 → 内容 680×1212 */
#define BOARD_BUS_WIDTH       8
#define BOARD_BUS_SPEED_MHZ   20

/* ---------------- EPD 并行总线 ---------------- */
#define BOARD_EPD_D0          8
#define BOARD_EPD_D1          9
#define BOARD_EPD_D2          10
#define BOARD_EPD_D3          11
#define BOARD_EPD_D4          12
#define BOARD_EPD_D5          13
#define BOARD_EPD_D6          14
#define BOARD_EPD_D7          15
#define BOARD_EPD_XCL         16        /* 像素时钟 */
#define BOARD_EPD_XLE         17        /* 锁存 */
#define BOARD_EPD_XOE         18        /* 输出使能（低有效） */
#define BOARD_EPD_XSTL        4         /* 行起始 */
#define BOARD_EPD_MODE        19
#define BOARD_EPD_CKV         40        /* 栅极时钟 */
#define BOARD_EPD_SPV         35        /* 栅极起始脉冲 */
#define BOARD_EPD_BORDER      37

/* ---------------- 共享 I2C / IO 扩展器 ---------------- */
#define BOARD_I2C_SDA         0
#define BOARD_I2C_SCL         1
#define BOARD_I2C_HZ          400000
#define BOARD_IOEXP_INT_GPIO  2
/* TCA9555 位编号：P0x = x，P1x = 8+x */
#define BOARD_IO_VCOM_CTRL    0         /* P0.0 */
#define BOARD_IO_PWRUP        1         /* P0.1 */
#define BOARD_IO_WAKEUP       2         /* P0.2 */
#define BOARD_IO_MOTOR        3         /* P0.3 */
#define BOARD_IO_PA_EN        4         /* P0.4 */
#define BOARD_IO_CAM_SCR      5         /* P0.5 */
#define BOARD_IO_PWR_GOOD     7         /* P0.7（输入） */
#define BOARD_IO_TP_RST       10        /* P1.2（触摸/4G/摄像头共享，禁止运行期拉低） */
#define BOARD_IO_PWR_PULSE    11        /* P1.3 */
#define BOARD_IO_BT_PA_PWR    12        /* P1.4 */
#define BOARD_IO_RTC_INT      14        /* P1.6 */
#define BOARD_IO_POWER_KEY    15        /* P1.7 */
/* CloudZao 的初值：P0=0x20、P1=0x14（P13 低） */
#define BOARD_IO_P0_INIT      0x20
#define BOARD_IO_P1_INIT      0x14

/* ---------------- 触摸 / 前光 / 其它 ---------------- */
#define BOARD_TOUCH_ADDR      0x38      /* FT6336U */
#define BOARD_TOUCH_INT       5
#define BOARD_FRONTLIGHT_COOL 6
#define BOARD_FRONTLIGHT_WARM 7
#define BOARD_RTC_ADDR        0x51      /* PCF8563 */
#define BOARD_GAUGE_ADDR      0x55      /* BQ27220 */
#define BOARD_CHARGER_ADDR    0x6B      /* CX25601N */
#define BOARD_ACCEL_ADDR      0x19      /* SC7A20H */

/* ---------------- 电源时序常量 ---------------- */
#define BOARD_TPS_ADDR              0x68    /* TPS65185（I2C 7 位；待按原理图/扫描最终确认） */
#define BOARD_IOEXP_ADDR            0x20    /* TCA9555（官方探测 0x20/0x24/0x21..0x27） */
#define BOARD_TPS_WAKEUP_DELAY_US   4000    /* 手册 ≥1800us，官方取 4ms */
#define BOARD_TPS_PWRGOOD_TIMEOUT_MS 200
#define BOARD_TPS_XOE_OFF_LEAD_US    12     /* XOE 拉低后 ≥12us 才能撤 VPOS/VNEG */
#define BOARD_VCOM_MV_DEFAULT        (-1290) /* 真机实测：-1290mV */

/* ---------------- 帧参数 ---------------- */
#define BOARD_FB_BYTES   ((BOARD_PANEL_W / 2) * BOARD_PANEL_H)   /* 415,872 B */
#define BOARD_FB_STRIDE  (BOARD_UI_W / 2)                        /* 342 B */
