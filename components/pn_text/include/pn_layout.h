/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：有界文本分页节点；字体度量由调用方提供。
 * English: bounded text page nodes using caller-provided font metrics.
 * 冻结：不栅格化、不分配、不保存永久页码；失败不消费reader。
 * Frozen: no rasterization, allocation or permanent page numbers; failures do not consume the reader.
 */
#pragma once
#include "pn_chapter_style.h"
#include "pn_text.h"
#define PN_PAGE_GLYPHS_MAX 4096

/// 英文词内的字母、数字和连接符。/ Letters, digits and connectors kept together within Latin words.
static inline bool pn_layout_word_char(uint32_t c){
    return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') ||
           c=='_' || c=='-' || c==0x27 || c==0x2019;
}
/// 英文词间分隔符放不下时挂在行尾，保留源位置，下一行从单词开始。/ Keep an overflowing word separator at the margin so the next line starts with the word.
static inline bool pn_layout_hang_space(uint32_t left,uint32_t right){
    return pn_layout_word_char(left) && (right==' ' || right=='\t');
}
/// 取得行内断行字符（非文本节点返回零）。/ Read a line-break code point, or zero for non-text nodes.
typedef uint32_t (*pn_layout_codepoint_fn)(const void *nodes,size_t index);
/// 在放得下的前缀中取最靠右的可断点；整行无断点时按行宽推进。/ Find the rightmost legal boundary, hard-wrapping only if the entire prefix is unbreakable.
size_t pn_layout_wrap_cut(const void *nodes,size_t begin,size_t limit,uint32_t following,pn_layout_codepoint_fn codepoint);

typedef struct {
    void *ctx; ///< 字体上下文 / Font context
    pn_status_t (*advance)(void *,uint32_t,int32_t *); ///< 26.6像素度量，含空白 / 26.6 pixel advance including whitespace
    pn_status_t (*heading_advance)(void *,uint32_t,int32_t *); ///< 可选：TXT章节标题26.6像素度量，NULL同正文 / Optional TXT chapter heading 26.6 advance; NULL uses body advance
    int heading_line_height; ///< 可选：TXT章节标题行高，0同正文 / Optional TXT chapter heading line height, 0 uses body
    int heading_ascent; ///< 可选：TXT章节标题上伸，0同正文 / Optional TXT chapter heading ascent, 0 uses body
    pn_status_t (*quote_advance)(void *,uint32_t,int32_t *); ///< 可选：引号文字的字宽 / Optional quote-glyph advance
    int quote_line_height,quote_ascent; ///< 引号段需要的垂直度量 / Vertical metrics required by quote paragraphs
} pn_font_metrics_t;
typedef struct {
    int width; ///< 正文区域宽度，不含边距 / Content width excluding margins
    int height; ///< 正文区域高度 / Content height
    int line_height; ///< 基线间距 / Baseline spacing
    int ascent; ///< 首行基线距离顶部 / First baseline distance from top
    int indent; ///< 段首缩进像素 / Paragraph indentation pixels
    int paragraph_gap; ///< 换段额外间距 / Extra paragraph gap
    int32_t letter_spacing_64; ///< 字间额外26.6间距，-2048..4096 / Extra inter-glyph spacing in 26.6 units, -2048 through 4096
    bool compact_paragraphs; ///< TXT忽略重复空行的额外高度，源字符仍保留 / TXT collapses repeated blank-line height while retaining source characters
    uint8_t chapter_align; ///< 章节标题对齐：0默认、1左、2中、3右 / Chapter heading alignment: 0 default, 1 left, 2 center, 3 right
    uint8_t chapter_gap; ///< 章节标题段后间距：0默认、1紧凑、2宽松、3宽敞 / Chapter heading trailing gap: 0 default, 1 compact, 2 loose, 3 wide
    bool chapter_style_txt; ///< 是否启用TXT独立章节行识别与标题排版 / Enable TXT standalone chapter-line detection and heading layout
    uint8_t chapter_style; ///< 章节装饰及留白 / Chapter design and insets
} pn_layout_t;
typedef struct {
    pn_text_char_t source; ///< 字符与原文件范围 / Character and original range
    int32_t x_64; ///< 行内26.6位置 / Horizontal 26.6 position
    int baseline; ///< 区域内基线 / Baseline within content area
    int32_t advance_64; ///< 字形度量 / Glyph advance
    uint8_t heading; ///< 正文为零；长题名可移到章号行下 / Zero for body; long titles can move below the number line
    uint8_t quote; ///< 位于已配对双引号内部 / Inside a matched double-quote span
    uint16_t chapter_mark; ///< 保留源锚点的章号标记 / Ordinal presentation attached to the source anchor
} pn_page_glyph_t;

enum { PN_TXT_WIDE_HEADING=2 }; ///< 整栏题名行 / Full-column title row

/// 判断一行独立文本（不含换行）是否为常见中英文章节标题。/ Check whether a standalone line of codepoints (without newline) matches a common CJK/English chapter heading.
bool pn_text_is_chapter_line(const uint32_t *cps,size_t count);
/// 识别有题名的中英文章号，返回题名起点。/ Parse a numbered heading with a subtitle and return the subtitle offset.
size_t pn_chapter_prefix(const uint32_t *chars,size_t count,uint16_t *mark);
enum { PN_CHAPTER_PREFIX_LIMIT=48, PN_CHAPTER_LABEL_BYTES=3*PN_CHAPTER_PREFIX_LIMIT+1 };
/// 将已识别的源章号转为 UTF-8，仅去除两端分隔符。/ Encode a recognized source ordinal in UTF-8, trimming surrounding separators only.
void pn_chapter_label(const uint32_t *chars,size_t count,char out[PN_CHAPTER_LABEL_BYTES]);
/// 满页末行留出一小段行距，防止阅读线紧贴版心底边。/ Leave a fraction of one line below a filled page so guides clear the bottom edge.
static inline int pn_layout_bottom_air(int line_height){return line_height<64?line_height/8:8;}
/// 安全叠加字间距（负字间距保留正向步进下限，防止窄字重叠或死循环）。/ Safely apply letter spacing (negative tracking preserves a positive advance floor against overlap or loops).
static inline int32_t pn_layout_tracked_advance(int32_t advance_64,int32_t letter_spacing_64){
    if(advance_64<=0)return advance_64;
    if(letter_spacing_64>=0)return advance_64+letter_spacing_64;
    int32_t floor_step=advance_64/2;
    if(floor_step<64)floor_step=advance_64<64?advance_64:64;
    int32_t step=advance_64+letter_spacing_64;
    return step<floor_step?floor_step:step;
}
typedef struct {
    pn_page_glyph_t *glyphs; ///< 调用方缓冲，最多4096项 / Caller buffer, up to 4096 entries
    size_t capacity; ///< 缓冲容量 / Buffer capacity
    size_t count; ///< 有效字符数量，含换行 / Valid character count including newlines
    uint64_t begin; ///< 页首源位置 / Page start source position
    uint64_t end; ///< 下页源位置 / Next page source position
    bool next_paragraph_start; ///< 下页是否从段首开始 / Whether next page starts a paragraph
    bool valid; ///< 仅成功返回后可用 / Usable only after successful return
} pn_text_page_t;
/// 返回共享页节点并推进reader；EMPTY为EOF；错误清valid/count，glyph缓冲可有部分内容。
/// Return shared page nodes and advance reader; EMPTY means EOF; errors clear valid/count but may leave partial buffer contents.
pn_status_t pn_text_paginate(pn_text_reader_t *reader,const pn_layout_t *layout,
    const pn_font_metrics_t *metrics,bool paragraph_start,pn_text_page_t *page);
/// 在已知字符边界截断本页，标题和引号仍依据完整源段落。/ End the page at a known character boundary while measuring headings and quotes against the full source paragraph.
pn_status_t pn_text_paginate_ending_at(pn_text_reader_t *reader,const pn_layout_t *layout,
    const pn_font_metrics_t *metrics,bool paragraph_start,uint64_t end,pn_text_page_t *page);
