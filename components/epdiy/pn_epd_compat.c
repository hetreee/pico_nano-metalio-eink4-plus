/*
 * pn_epd_compat.c — 上游 epdiy API → CloudZao RISC-V 驱动的转发层
 *
 * CloudZao 驱动与本层同属 epdiy 家族，多数 API 同名同义，
 * 这里只补上游有、CloudZao 缺的少数接口。
 */
#include "epdiy.h"
#include "epd_display.h"
#include "epd_highlevel.h"

/* CloudZao 提供的板级定义与面板描述符 */
extern const EpdBoardDefinition epd_board_adapter;
extern const EpdDisplay_t E0470A14_AF;

static int s_pclk_mhz = 20;

/* 上游用于切换 LCD 像素钟；本机由板级时序统一管理 */

/* 前导保持相跳过（epd_set_leading_skip / epd_last_leading_skip /
 * epd_leading_skip_discard）由 CloudZao 驱动的 render.c 原生实现，
 * 这里不再提供空桩，避免与 render.c 的强符号重复。 */

/* 上游的全区域刷新：语义等价于 CloudZao 的 update_area */


/* 本机板级定义：直接复用 CloudZao 已验证的板级适配 */
const EpdBoardDefinition epd_board_metalio = {0};   /* 占位，真实使用 epd_board_adapter */
