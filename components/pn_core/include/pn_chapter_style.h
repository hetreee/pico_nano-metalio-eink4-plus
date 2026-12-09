/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PN_CHAPTER_RAIL_WIDTH 6 ///< 章节标题左竖线宽度（像素） / Chapter heading rule width in pixels
#define PN_CHAPTER_RAIL_PAD 18 ///< 竖线样式预留的像素宽度 / Left gutter for the chapter rule in pixels

/// 章节样式的持久编号。前两项兼容原有设置。/ Persistent heading designs; the first two retain their original IDs.
typedef enum {
    PN_CHAPTER_ORIGINAL, PN_CHAPTER_RAIL, PN_CHAPTER_DIAGONAL, PN_CHAPTER_FOLIO,
    PN_CHAPTER_TICKET, PN_CHAPTER_RIBBON, PN_CHAPTER_SEAL, PN_CHAPTER_DRYBRUSH,
    PN_CHAPTER_RIDGE, PN_CHAPTER_TIDE, PN_CHAPTER_ENGRAVED_WAVE, PN_CHAPTER_FISHTAIL,
    PN_CHAPTER_RAIN, PN_CHAPTER_RETIRED_13, PN_CHAPTER_FAULT, PN_CHAPTER_SPINE, PN_CHAPTER_AXIAL, PN_CHAPTER_TYPEBLOCK,
    PN_CHAPTER_OPEN_FRAME, PN_CHAPTER_RISING_SLASH, PN_CHAPTER_RAISED_LABEL, PN_CHAPTER_ARROW_BAND,
    PN_CHAPTER_CROSS_RULE, PN_CHAPTER_SPLIT_REGISTER, PN_CHAPTER_ROUND_BADGE, PN_CHAPTER_DIAMOND_TAB,
    PN_CHAPTER_STYLE_COUNT
} pn_chapter_style_t;

/// 可选章饰使用稳定编号；旧编号 13 仅供读取存档。/ Design IDs are stable; ID 13 is reserved for legacy records.
static inline bool pn_chapter_style_available(unsigned design){
    return design<PN_CHAPTER_STYLE_COUNT && design!=PN_CHAPTER_RETIRED_13;
}

typedef struct {
    int left,right,top,bottom; ///< 与装饰分开的正文留白 / Insets reserved for ornament strokes
    bool split; ///< TXT 章号与同行副标题分行 / Put a TXT chapter marker and subtitle on separate lines
} pn_chapter_insets_t;
/// 首个源字符存章号加二，余下前缀为一，未编号章首为最大值。/ The opener carries ordinal + 2; suffix and unnumbered start have distinct sentinels.
enum { PN_CHAPTER_PREFIX=1, PN_CHAPTER_KEEP_NUMBER=0x4000, PN_CHAPTER_PLAIN_START=UINT16_MAX };
static inline bool pn_chapter_hidden(uint16_t mark){return mark>0 && mark<PN_CHAPTER_KEEP_NUMBER;}
typedef struct {
    uint16_t height,left,right,title_top,title_bottom,title_width; ///< 1024 像素母版的题名区域 / Title coordinates on the 1024-pixel master
    uint16_t number_x,number_y,number_w,number_h; ///< 真实章号的字面范围 / Ink box of the live chapter number
} pn_press_geometry_t;
/// 章号与题名的光学网格，以一栏 1024 单位计。/ Optical number and title grids in 1024 units per column.
static inline const pn_press_geometry_t *pn_press_geometry(unsigned design){
    static const pn_press_geometry_t plates[PN_CHAPTER_STYLE_COUNT]={
        [PN_CHAPTER_DIAGONAL] ={239,28,650,92,172,382,720,22,248,191},
        [PN_CHAPTER_FOLIO]    ={245,95,872,87,165,351,83,18,130,40},
        [PN_CHAPTER_TICKET]   ={207,97,881,75,153,365,74,10,104,61},
        [PN_CHAPTER_RIBBON]   ={232,190,960,87,167,397,26,22,103,53},
        [PN_CHAPTER_SEAL]     ={226,235,934,65,151,358,66,64,85,73},
        [PN_CHAPTER_DRYBRUSH]      ={252,125,765,68,150,375,117,1,190,43},
        [PN_CHAPTER_RIDGE]    ={233,26,605,73,154,385,25,12,151,42},
        [PN_CHAPTER_TIDE]     ={240,250,950,75,156,372,250,8,220,41},
        [PN_CHAPTER_ENGRAVED_WAVE]     ={277,119,762,73,154,377,112,3,190,43},
        [PN_CHAPTER_FISHTAIL] ={244,89,935,103,186,360,402,40,220,41},
        [PN_CHAPTER_RAIN]     ={223,43,594,78,164,386,40,15,151,42},
        [PN_CHAPTER_FAULT]    ={214,288,956,79,166,387,12,13,233,172},
        [PN_CHAPTER_SPINE]    ={232,200,916,74,158,364,49,61,92,70},
        [PN_CHAPTER_AXIAL]    ={239,65,959,108,187,351,454,17,116,58},
        [PN_CHAPTER_TYPEBLOCK]={232,390,966,70,152,382,16,17,305,181},
        [PN_CHAPTER_OPEN_FRAME]    ={240,126,845,75,153,360,0,0,0,0},
        [PN_CHAPTER_RISING_SLASH]  ={232,425,971,79,156,362,34,8,267,149},
        [PN_CHAPTER_RAISED_LABEL]  ={236,196,839,94,168,347,358,0,277,96},
        [PN_CHAPTER_ARROW_BAND]    ={231,72,853,94,171,306,45,1,330,48},
        [PN_CHAPTER_CROSS_RULE]    ={184,286,919,39,115,360,41,15,185,95},
        [PN_CHAPTER_SPLIT_REGISTER]={176,301,874,45,125,364,30,11,205,132},
        [PN_CHAPTER_ROUND_BADGE]   ={197,234,912,42,124,370,0,0,0,0},
        [PN_CHAPTER_DIAMOND_TAB]   ={236,215,947,89,168,360,215,10,530,47},
    };
    return design<PN_CHAPTER_STYLE_COUNT && plates[design].height?&plates[design]:0;
}
/// 长题侧饰的目标范围和原版取景范围，均在 1024 单位网格中。/ Destination and original artwork crop in master units.
typedef struct {uint16_t x,y,w,h,sx,sy,sw,sh;} pn_chapter_float_t;
static inline const pn_chapter_float_t *pn_chapter_float(unsigned design,bool right){
    static const pn_chapter_float_t art[PN_CHAPTER_STYLE_COUNT][2]={
        [PN_CHAPTER_SPINE]={{5,8,144,162,24,15,142,173}},
        [PN_CHAPTER_RIDGE]={[1]={705,82,306,45,599,97,399,59}},
        [PN_CHAPTER_TIDE]={[1]={711,94,297,56,497,105,500,95}},
        [PN_CHAPTER_RAIN]={[1]={788,75,220,117,712,32,253,135}},
        [PN_CHAPTER_DIAGONAL]={[1]={772,8,236,173,714,12,262,194}},
        [PN_CHAPTER_TYPEBLOCK]={{5,10,231,162,10,6,303,216}},
        [PN_CHAPTER_FAULT]={{8,9,204,143,8,7,256,180}},
        [PN_CHAPTER_OPEN_FRAME]={[1]={883,37,124,79,626,64,128,91}},
        [PN_CHAPTER_RISING_SLASH]={{3,7,235,128,24,4,420,212}},
        [PN_CHAPTER_RAISED_LABEL]={{45,138,66,5,148,131,33,6},{916,138,62,5,850,131,33,6}},
        [PN_CHAPTER_ARROW_BAND]={[1]={923,116,72,43,859,113,75,43}},
        [PN_CHAPTER_CROSS_RULE]={{4,7,194,128,33,11,227,154}},
        [PN_CHAPTER_SPLIT_REGISTER]={{5,10,191,109,25,7,262,148},{948,67,59,9,813,78,54,10}},
        [PN_CHAPTER_ROUND_BADGE]={{6,12,140,140,47,13,143,143}},
        [PN_CHAPTER_DIAMOND_TAB]={{5,86,122,109,34,48,137,127}}
    };
    return design<PN_CHAPTER_STYLE_COUNT && art[design][right].w?&art[design][right]:0;
}
/// 长题借用整栏，按各款章眉和收尾图案预留上下边距。/ Long titles use the full column between design-specific head and foot ornaments.
static inline pn_press_geometry_t pn_chapter_wide_plate(unsigned design){
    pn_press_geometry_t p={.left=12,.right=1012,.title_top=95,.title_bottom=177};
    int foot=26;
    switch(design){
        case PN_CHAPTER_FOLIO:case PN_CHAPTER_SPINE:case PN_CHAPTER_OPEN_FRAME:p.left=35;foot=35;break;
        case PN_CHAPTER_TICKET:case PN_CHAPTER_RAISED_LABEL:p.left=39;p.right=985;foot=39;break;
        case PN_CHAPTER_ARROW_BAND:p.left=30;p.right=998;foot=32;break;
        case PN_CHAPTER_RIBBON:p.left=24;break;
        case PN_CHAPTER_SEAL:case PN_CHAPTER_DIAGONAL:case PN_CHAPTER_TYPEBLOCK:p.title_top=116;p.title_bottom=198;break;
        case PN_CHAPTER_RIDGE:case PN_CHAPTER_TIDE:case PN_CHAPTER_RAIN:foot=88;break;
        case PN_CHAPTER_DRYBRUSH:foot=95;break;
        case PN_CHAPTER_ENGRAVED_WAVE:foot=192;break;
        case PN_CHAPTER_ROUND_BADGE:p.title_top=111;p.title_bottom=193;foot=35;break;
        default:break;
    }
    const pn_chapter_float_t *left=pn_chapter_float(design,false),*right=pn_chapter_float(design,true);
    if((left || right) && (design==PN_CHAPTER_SEAL || design==PN_CHAPTER_SPINE || design==PN_CHAPTER_DIAGONAL ||
       design==PN_CHAPTER_TYPEBLOCK || design==PN_CHAPTER_FAULT || design==PN_CHAPTER_OPEN_FRAME ||
       design==PN_CHAPTER_RISING_SLASH || design==PN_CHAPTER_CROSS_RULE || design==PN_CHAPTER_SPLIT_REGISTER ||
       design==PN_CHAPTER_ROUND_BADGE)){p.title_top=36;p.title_bottom=118;}
    if(design==PN_CHAPTER_RIDGE || design==PN_CHAPTER_TIDE || design==PN_CHAPTER_RAIN)foot=24;
    // 上框折角和底边圆点分别预留净距。/ Leave clearance below the corner lip and above the footer dots.
    if(design==PN_CHAPTER_OPEN_FRAME){p.title_top=76;p.title_bottom=158;}
    if(design==PN_CHAPTER_ROUND_BADGE)foot=45;
    if(design==PN_CHAPTER_SEAL){
        p.left=24;p.title_top=132;p.title_bottom=214;foot=16;
    }
    p.height=p.title_bottom+foot;
    if(left && p.height<left->y+left->h+6)p.height=left->y+left->h+6;
    if(right && p.height<right->y+right->h+6)p.height=right->y+right->h+6;
    return p;
}
static inline int pn_press_scale(int coordinate,int width){return (coordinate*width+512)/1024;}
/// 艺术章首按实际字面留出纸白。/ Reserve an ink-free title bay in each art opener.
static inline bool pn_chapter_art_plate(unsigned design){
    return design==PN_CHAPTER_DRYBRUSH || design==PN_CHAPTER_ENGRAVED_WAVE;
}
/// 数字以横向切口排印的两款章饰。/ Plates with a horizontally split numeral.
static inline bool pn_chapter_split_numeral(unsigned design){return design==PN_CHAPTER_FAULT || design==PN_CHAPTER_SPLIT_REGISTER;}
/// 题签使用原文章号，其余款式使用各自的数字字样。/ These captions print the source ordinal verbatim.
static inline bool pn_chapter_uses_source_label(unsigned design){
    return pn_chapter_art_plate(design) || design==PN_CHAPTER_ARROW_BAND || design==PN_CHAPTER_DIAMOND_TAB || design==PN_CHAPTER_FISHTAIL ||
           design==PN_CHAPTER_FOLIO || design==PN_CHAPTER_RIDGE || design==PN_CHAPTER_TIDE || design==PN_CHAPTER_RAIN;
}
/// 题名带上方固定，下方随末行移动，跨带的边线连续延长。/ Anchor the top, translate the foot, and extend edges through the title bay.
static inline int pn_press_y(const pn_press_geometry_t *plate,int width,int y,int extra){
    int offset=y<=plate->title_top?0:y>=plate->title_bottom?extra:extra*(y-plate->title_top)/(plate->title_bottom-plate->title_top);
    return pn_press_scale(y,width)+offset;
}
/// 反白跨栏的共同墨色边界，半字节帧按像素裁切。/ Shared knockout boundary in the packed frame.
static inline int pn_chapter_reverse_width(unsigned design,int width){return design==PN_CHAPTER_ARROW_BAND?width:design==PN_CHAPTER_RIBBON?pn_press_scale(403,width):0;}
/// 方寸闲章的长题优先在分句边界折行。/ Prefer a phrase boundary when wrapping long titles under the seal.
static inline bool pn_chapter_phrase_break(unsigned design,uint32_t cp){
    return design==PN_CHAPTER_SEAL &&
           (cp==0xff0c || cp==0x3001 || cp==0xff1a || cp==0x2014 || cp==',' || cp==':');
}
/// 中轴版默认居中，显式对齐优先。/ The axial design centers by default and honors explicit overrides.
static inline uint8_t pn_chapter_alignment(unsigned design,uint8_t align){return !align && (design==PN_CHAPTER_AXIAL || design==PN_CHAPTER_FISHTAIL || design==PN_CHAPTER_RAISED_LABEL)?2:align;}
/// 首行题名的光学位置和字身外留白。/ Optical position and leading of the opening title line.
static inline pn_chapter_insets_t pn_press_opening(const pn_press_geometry_t *plate,int width,int ascent,int line_height){
    int height=pn_press_scale(plate->height,width);
    int bay=pn_press_scale(plate->title_bottom-plate->title_top,width);
    if(ascent>bay)height+=ascent-bay;
    int center=pn_press_scale((plate->title_top+plate->title_bottom)/2,width);
    int top=center-(ascent>bay?bay:ascent)*7/10;if(top<0)top=0;
    int bottom=height-top-line_height;if(bottom<0)bottom=0;
    // 扣除汉字左边承和基线以上留白，按字面而非字身对齐。/ Align the ink rather than the em square, allowing for the CJK sidebearing.
    int left=pn_press_scale(plate->left,width)-pn_press_scale(plate->title_bottom-plate->title_top,width)/10;
    return (pn_chapter_insets_t){left,width-pn_press_scale(plate->right,width),top,bottom,false};
}
/// 留白随栏宽缩放；顶部空间仅由章首占用。/ Scale gutters to the column; reserve top space only on the opening row.
static inline pn_chapter_insets_t pn_chapter_insets(unsigned design,int width){
    (void)width;
    if(design==PN_CHAPTER_RAIL)return (pn_chapter_insets_t){PN_CHAPTER_RAIL_PAD,0,0,0,true};
    return (pn_chapter_insets_t){0};
}

/// 同源分页的当前行可用宽度。/ Resolve the shared gutters of the current heading row.
static inline pn_chapter_insets_t pn_chapter_row_insets(unsigned design,int width,bool wide){
    if(wide){
        pn_press_geometry_t plate=pn_chapter_wide_plate(design);
        return pn_press_opening(&plate,width,0,0);
    }
    const pn_press_geometry_t *plate=pn_press_geometry(design);
    if(plate)return pn_press_opening(plate,width,0,0);
    return pn_chapter_insets(design,width);
}

/// 左图标为全题建立统一起排线，右图案只影响与其同高的行。/ Hang every title row from the same left edge, excluding right-side art only on intersecting rows.
static inline pn_chapter_insets_t pn_chapter_flow_row(unsigned design,int width,int top,int height){
    pn_chapter_insets_t row=pn_chapter_row_insets(design,width,true);
    for(unsigned side=0;side<2;side++){
        const pn_chapter_float_t *f=pn_chapter_float(design,side!=0);
        if(!f)continue;
        if(side && (top+height<=pn_press_scale(f->y,width)-2 || top>=pn_press_scale(f->y+f->h,width)+2))continue;
        int gutter=pn_press_scale((side?1024-f->x:f->x+f->w)+12,width);
        if(side){if(row.right<gutter)row.right=gutter;}
        else if(row.left<gutter)row.left=gutter;
    }
    return row;
}
