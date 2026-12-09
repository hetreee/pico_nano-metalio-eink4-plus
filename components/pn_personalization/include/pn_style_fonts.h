/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_font_asset.h"
#include "pn_font_chain.h"
#include "pn_catalog.h"
#include "pn_style.h"
#define PN_STYLE_FONT_BACK 0
#define PN_STYLE_FONT_PREVIOUS 1
#define PN_STYLE_FONT_NEXT 2
#define PN_STYLE_FONT_BODY 3
#define PN_STYLE_FONT_FALLBACK 4
#define PN_STYLE_FONT_CJK 5
#define PN_STYLE_FONT_ROW 6

typedef struct {
    pn_font_asset_t assets[2]; ///< 标题和引号的独立字体 / Independent title and quote faces
    pn_book_id_t keys[2]; ///< 已解析选择，包括本次无法访问的文件 / Resolved selections, including unavailable files
} pn_style_fonts_t;
/// 准备两个字体来源，失效文件回退正文。/ Prepare two font sources, falling back to the body when a file is unavailable.
pn_status_t pn_style_fonts_prepare(pn_style_fonts_t *,const pn_style_t *,pn_pool_t *,pn_media_t *,const pn_media_lease_t *,pn_media_t *,const pn_media_lease_t *,const char *);
/// 关闭选定字体资源。/ Close selected font resources.
void pn_style_fonts_close(pn_style_fonts_t *);
/// 释放引擎，保留已核验来源。/ Release engines while retaining verified sources.
void pn_style_fonts_suspend(pn_style_fonts_t *);
/// 校验可用选定字体的保留来源。/ Validate retained sources for available chosen fonts.
pn_status_t pn_style_fonts_validate(const pn_style_fonts_t *);
/// 选定文件优先，缺字沿正文回退链查找。/ Prefer the selected file and use the body chain for missing glyphs.
pn_status_t pn_style_fonts_choose(pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,uint32_t,pn_font_choice_t *);
/// 绘制与度量使用同一来源。/ Render with the same source used for measurement.
pn_status_t pn_style_fonts_draw(pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,pn_frame_t *,uint32_t,int32_t,int,bool,bool,uint8_t ink,int reverse_width);
/// 合入选定字体的垂直度量。/ Include the selected face's vertical metrics.
pn_status_t pn_style_fonts_vertical(pn_style_fonts_t *,unsigned,pn_font_chain_t *,int *,int *);
/// 构造按有效字体区分的缓存身份。/ Derive cache identity from effective fonts.
void pn_style_fonts_effective(const pn_style_fonts_t *,pn_style_t *);

typedef struct {
    pn_pool_t *pool; ///< 借用配置页内存池 / Borrowed settings pool
    pn_media_t *images,*state; ///< 字体介质及配置介质 / Font and settings media
    const char *directory,*root; ///< 借用字体目录及配置根路径 / Borrowed font directory and settings root
    pn_catalog_page_t *page; ///< 选择页有界目录分页 / Bounded catalog page while choosing
    char labels[2][128]; ///< 当前字体的显示名称 / Display names of both selected fonts
} pn_style_font_picker_t;
/// 读取当前显示名称，文件不存在时保留选择。/ Refresh display names, retaining the choice if the file is absent.
void pn_style_font_picker_labels(pn_style_font_picker_t *,const pn_style_t *);
/// 打开或翻动字体目录。/ Open or page through the font catalog.
pn_status_t pn_style_font_picker_page(pn_style_font_picker_t *,int);
/// 释放目录页。/ Release the catalog page.
void pn_style_font_picker_close(pn_style_font_picker_t *);
/// 将选择写入排版草稿。/ Set the font in the typesetting draft.
pn_status_t pn_style_font_picker_select(pn_style_font_picker_t *,pn_style_t *,unsigned,int);
/// 绘制选择页和命中按钮。/ Paint the font picker and hit-test its controls.
pn_status_t pn_style_font_picker_render(const pn_style_font_picker_t *,const pn_style_t *,unsigned,pn_font_t *,pn_frame_t *,const char *);
/// 绘制当前字体选项入口。/ Paint the current font selection entry.
pn_status_t pn_style_font_entry(pn_font_t *,pn_frame_t *,const char *,const char *,int,int);
/// 读取选择页命中命令。/ Return the picker command at a touch position.
int pn_style_font_picker_hit(const pn_style_font_picker_t *,int,int);
