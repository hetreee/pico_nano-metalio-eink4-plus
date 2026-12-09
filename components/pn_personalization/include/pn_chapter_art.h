/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_style.h"
#include "pn_widgets.h"

/// 标题装饰名称。/ Display name of a heading design.
const char *pn_chapter_name(unsigned design);
typedef struct {
    int left,right; ///< 相对正文栏的可见文字首尾，单位像素。/ Visible text edges relative to the column, in pixels.
    int first_baseline,first_pixels; ///< 首行基线相对章饰顶端的距离和实际字号 / First title baseline from the plate top and its actual type size
    bool wide; ///< 题名已扩展到整栏 / The title uses the full column
    pn_pool_t *upright_pool; ///< 竖排章号字形暂存池 / Scratch pool for upright type in a rotated plate.
    const char *label; ///< 借用本行折叠的原文章号，已显示或未编号时为空 / Borrow the folded source label, absent when visible in the title or unnumbered
} pn_chapter_span_t;
/// 汇总所有题名行的字面边界，饰线据此避让文字。/ Enclose the ink from every title row before painting the plate.
static inline void pn_chapter_span_add(pn_chapter_span_t *span,int32_t x,int32_t advance){
    int left=x/64,right=(x+advance+63)/64;
    if(!span->right || left<span->left)span->left=left;
    if(right>span->right)span->right=right;
}
/// 在完整题名的高度内绘制原款章饰。/ Paint the selected plate around the entire title.
pn_status_t pn_chapter_draw(pn_font_t *,pn_frame_t *,unsigned design,int x,int y,int width,int height,pn_chapter_span_t title,bool first,uint16_t mark);
/// 绘制可容纳的样本并返回占用高度，空间不足时为零。/ Paint the sample if it fits and report the occupied height, or zero.
pn_status_t pn_chapter_sample(pn_font_t *,pn_frame_t *,const pn_style_t *,int x,int y,int width,int px,int available_height,bool center_sample,int *height);
enum { PN_CHAPTER_PAGES=3 };
/// 根据保存的样式返回所属图选页。/ Find the gallery page containing a saved design.
unsigned pn_chapter_gallery_page(unsigned design);
/// 绘制章节样式选择页。/ Draw the chapter style gallery.
pn_status_t pn_chapter_gallery(pn_font_t *,pn_frame_t *,const pn_style_t *,unsigned page);
/// 返回样式编号、样式总数加目标页，或空白 -1。/ Return a design ID, a page offset by the design count, or -1 for empty space.
int pn_chapter_gallery_hit(int x,int y,unsigned page);

/// 将同一章饰印版映射到由右向左的列。/ Map the existing chapter plate into a right-to-left column.
pn_status_t pn_chapter_flow_draw(pn_pool_t *,pn_font_t *,pn_frame_t *,bool vertical,unsigned design,int y,int width,int height,pn_chapter_span_t,bool first,uint16_t mark);
