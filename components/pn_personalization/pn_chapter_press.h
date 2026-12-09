/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_chapter_art.h"
/// 按书页宽度绘制章号、轴线和色块。/ Draw the live number, rules and solids at the current measure.
pn_status_t pn_chapter_press_draw(pn_font_t *,pn_frame_t *,unsigned design,int x,int y,int width,int band,pn_chapter_span_t title,uint16_t mark);
/// 以实际字宽排印完整章号并回传所用宽度。/ Fit the full original ordinal and return its measured width.
pn_status_t pn_chapter_print_label(pn_pool_t *,pn_font_t *font,pn_frame_t *frame,const char *label,int x,int baseline,int room,int pixels,pn_align_t align,int *used);
/// 以真实章号绘制参考图形，可适配通栏长题。/ Paint a reference motif with the live ordinal or its compact masthead.
pn_status_t pn_chapter_graphic_draw(pn_font_t *,pn_frame_t *,unsigned design,int x,int y,int width,int extra,pn_chapter_span_t title,uint16_t mark);
/// 以实际字体叠印动态样章，返回占用高度。/ Typeset a live sample with the actual font and report its occupied height.
pn_status_t pn_chapter_press_sample(pn_font_t *,pn_frame_t *,const pn_style_t *,int x,int y,int width,int px,int available,bool center,int *height);

/// 在章饰的逻辑坐标下量字，竖排按正立字格。/ Measure an ornament label in logical plate coordinates.
pn_status_t pn_plate_measure(pn_pool_t *,pn_font_t *,const char *,int *);
/// 横排直接印字，竖排先逐字逆转，章饰转向后字形正立。/ Counter-rotate individual glyphs before orienting a vertical plate.
pn_status_t pn_plate_text(pn_pool_t *,pn_font_t *,pn_frame_t *,const char *,int x,int baseline,int room,pn_align_t,uint8_t ink,bool bold,bool italic);
