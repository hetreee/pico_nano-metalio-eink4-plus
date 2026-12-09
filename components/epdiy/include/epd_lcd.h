#pragma once

/*
 * 上游 output_lcd/epd_lcd.h 的类型在 CloudZao 驱动里只有一份定义（lcd_driver.h）。
 * 这里直接转发，避免同一结构体出现两份布局（ODR）——上层的 LcdLineTiming_t /
 * LcdEpdConfig_t 必须和驱动看到的完全一致，否则 epd_lcd_set_line_timing() 收到的
 * 就是错位的字段。
 * / The structs live in exactly one place in this tree (lcd_driver.h). Forwarding
 * keeps a single layout for LcdLineTiming_t / LcdEpdConfig_t across components.
 */
#include "cloudzao/boards/common/display/epdiy/output_lcd/lcd_driver.h"
