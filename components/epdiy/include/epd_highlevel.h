/* 桥接：上游名 → CloudZao 驱动（同类型名，仅路径不同） */
#pragma once
#include "cloudzao/boards/common/display/epdiy/epd_highlevel.h"

/* 兼容层补充声明（CloudZao 侧由 pn_epd_compat.c 实现） */
enum EpdDrawError epd_hl_update_area_full(EpdiyHighlevelState *hl, enum EpdDrawMode mode, int temperature, EpdRect area);
