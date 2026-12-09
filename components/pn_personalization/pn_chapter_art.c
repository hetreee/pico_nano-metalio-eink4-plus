/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_chapter_art.h"
#include "pn_chapter_press.h"
#include <stdio.h>

static const char *const labels[PN_CHAPTER_STYLE_COUNT]={
    "原书样式","左竖线","斜切落款","双线版框","叠印题签","跨栏反白","方寸闲章","飞白入行",
    "山际","潮生","潮汐版纹","鱼尾书眉","檐下听雨",NULL,"断层嵌题","书口窄签","中轴留白","活字错落",
    "折角开框","斜分章号","浮号题签","反白箭带","十字分栏","断字叠排","圆章题记","双菱尾签"
};
// 图选位置与持久编号独立，各列按书籍气质编排。/ Organize the gallery by family independently of persistent IDs.
static const uint8_t order[]={
    PN_CHAPTER_ORIGINAL,PN_CHAPTER_FOLIO,PN_CHAPTER_RAIL,PN_CHAPTER_FISHTAIL,PN_CHAPTER_SEAL,PN_CHAPTER_SPINE,
    PN_CHAPTER_RIDGE,PN_CHAPTER_DRYBRUSH,PN_CHAPTER_TIDE,PN_CHAPTER_ENGRAVED_WAVE,PN_CHAPTER_RAIN,
    PN_CHAPTER_FAULT,PN_CHAPTER_RIBBON,PN_CHAPTER_DIAGONAL,PN_CHAPTER_TYPEBLOCK,PN_CHAPTER_TICKET,PN_CHAPTER_AXIAL,
    PN_CHAPTER_OPEN_FRAME,PN_CHAPTER_RISING_SLASH,PN_CHAPTER_RAISED_LABEL,PN_CHAPTER_ARROW_BAND,
    PN_CHAPTER_CROSS_RULE,PN_CHAPTER_SPLIT_REGISTER,PN_CHAPTER_ROUND_BADGE,PN_CHAPTER_DIAMOND_TAB
};
const char *pn_chapter_name(unsigned design){return labels[pn_chapter_style_available(design)?design:PN_CHAPTER_ORIGINAL];}
// 最后一页按参考图两列四行展示；边界同时用于绘制、命中和恢复。/ Keep all eight reference styles on the final spread; share boundaries for drawing, hit testing and reopen.
static const unsigned page_start[PN_CHAPTER_PAGES+1]={0,10,17,sizeof order/sizeof order[0]};
unsigned pn_chapter_gallery_page(unsigned design){
    for(unsigned page=0;page<PN_CHAPTER_PAGES;page++){
        for(unsigned i=page_start[page];i<page_start[page+1];i++)if(order[i]==design)return page;
    }
    return 0;
}
pn_status_t pn_chapter_draw(pn_font_t *font,pn_frame_t *f,unsigned design,int x,int y,int w,int h,pn_chapter_span_t title,bool first,uint16_t mark){
    if(w<=0 || h<=0)return PN_OK;
    // 用原画布的行视图限制章饰，不覆盖相邻正文或图选的标题。/ Clip ornaments to this row on the original canvas so adjacent text and captions stay clear.
    int ox=x>0?(x&~1):0,oy=y>0?y:0;
    int rx=x+w<f->width?x+w:f->width,ry=y+h<f->height?y+h:f->height;
    if(ox>=rx || oy>=ry)return PN_OK;
    pn_frame_t band={f->pixels+oy*f->stride+ox/2,rx-ox,ry-oy,f->stride};
    f=&band;x-=ox;y-=oy;
    if(design==PN_CHAPTER_RAIL){pn_frame_rect(f,x+1,y,PN_CHAPTER_RAIL_WIDTH,h,3);return PN_OK;}
    return first && pn_press_geometry(design)?pn_chapter_press_draw(font,f,design,x,y,w,h,title,mark):PN_OK;
}

pn_status_t pn_chapter_sample(pn_font_t *font,pn_frame_t *frame,const pn_style_t *style,int x,int y,int width,int px,int available_height,bool center_sample,int *height){
    if(pn_press_geometry(style->chapter_style))
        return pn_chapter_press_sample(font,frame,style,x,y,width,px,available_height,center_sample,height);
    pn_chapter_insets_t inset=pn_chapter_insets(style->chapter_style,width);
    int span=width-inset.left-inset.right,pitch=px+8;
    const char *lines[3]={"第三章 山中来信","山中来信","来信"};
    int rows=1,measured=0;*height=0;
    pn_status_t s=pn_font_size(font,px);
    if(s==PN_OK)s=pn_w_text_width(font,lines[0],&measured);
    if(s==PN_OK && (inset.split || measured>span)){
        lines[0]="第三章";rows=2;
        s=pn_w_text_width(font,lines[1],&measured);
        if(s==PN_OK && measured>span){lines[1]="山中";rows=3;}
    }
    if(s!=PN_OK || rows*pitch+inset.top>available_height)return s;
    *height=rows*pitch+inset.top;
    if(center_sample)y+=(available_height-*height)/2;
    pn_align_t align=style->chapter_align==2?PN_ALIGN_CENTER:style->chapter_align==3?PN_ALIGN_RIGHT:PN_ALIGN_LEFT;
    for(int i=0;i<rows && s==PN_OK;i++){
        int top=y+i*pitch+(i?inset.top:0);
        int cap=i?0:inset.top;
        s=pn_chapter_draw(font,frame,style->chapter_style,x,top,width,pitch+cap,(pn_chapter_span_t){0},i==0,5);
        if(s==PN_OK)s=pn_w_text_slant_ex(font,frame,lines[i],x+inset.left,top+cap+px+2,span,align,style->chapter_style==PN_CHAPTER_RIBBON?15:PN_UI_INK,style->chapter_bold,style->chapter_italic);
    }
    return s;
}

enum { CARD_Y=136,CARD_END=1056,CARD_W=300,CARD_PITCH_X=320,CARD_GAP_Y=10,NAV_Y=1092,NAV_H=70 };

static unsigned gallery_slots(unsigned page){return page_start[page+1]-page_start[page];}
static int gallery_pitch(unsigned page){return (CARD_END-CARD_Y)/(int)((gallery_slots(page)+1)/2);}

pn_status_t pn_chapter_gallery(pn_font_t *font,pn_frame_t *frame,const pn_style_t *style,unsigned page){
    if(page>=PN_CHAPTER_PAGES)return PN_INVALID;
    pn_status_t s=pn_w_header(font,frame,"< 返回","选择标题样式",NULL);
    pn_style_t sample=*style;
    int pitch=gallery_pitch(page),height=pitch-CARD_GAP_Y;
    for(unsigned slot=0;slot<gallery_slots(page) && s==PN_OK;slot++){
        unsigned design=order[page_start[page]+slot];
        int x=32+(int)(slot%2)*CARD_PITCH_X,y=CARD_Y+(int)(slot/2)*pitch;
        bool selected=design==style->chapter_style;
        if(selected)pn_w_round_stroke(frame,x,y,CARD_W,height,8,2,2);
        pn_frame_rect(frame,x+16,y+height-40,CARD_W-32,1,10);
        sample.chapter_style=(uint8_t)design;
        int used;
        s=pn_chapter_sample(font,frame,&sample,x+16,y+5,CARD_W-32,24,height-89,true,&used);
        if(s==PN_OK)s=pn_font_size(font,15);
        if(s==PN_OK)s=pn_w_text_ex(font,frame,"夜雨初歇，青石路上还有水光。",x+17,y+height-66,CARD_W-34,PN_ALIGN_LEFT,5,false);
        if(s==PN_OK)s=pn_w_text_ex(font,frame,"远处传来一声船笛。",x+17,y+height-47,CARD_W-34,PN_ALIGN_LEFT,5,false);
        if(s==PN_OK)s=pn_font_size(font,22);
        if(s==PN_OK)s=pn_w_text_ex(font,frame,labels[design],x+16,y+height-11,CARD_W-32,PN_ALIGN_LEFT,3,false);
        if(selected && s==PN_OK){
            s=pn_font_size(font,18);
            if(s==PN_OK)s=pn_w_text_ex(font,frame,"已选",x+185,y+height-11,96,PN_ALIGN_RIGHT,4,false);
        }
    }
    if(s==PN_OK)s=pn_font_size(font,24);
    if(s==PN_OK && page>0)s=pn_w_button(font,frame,"上一页",32,NAV_Y,180,NAV_H,0);
    if(s==PN_OK && page+1<PN_CHAPTER_PAGES)s=pn_w_button(font,frame,"下一页",472,NAV_Y,180,NAV_H,0);
    char pagination[24];snprintf(pagination,sizeof pagination,"%u / %u",page+1,(unsigned)PN_CHAPTER_PAGES);
    if(s==PN_OK)s=pn_w_text_ex(font,frame,pagination,220,NAV_Y+44,244,PN_ALIGN_CENTER,5,false);
    return s;
}
int pn_chapter_gallery_hit(int x,int y,unsigned page){
    if(x<32 || x>=652 || page>=PN_CHAPTER_PAGES || y<CARD_Y)return -1;
    if(y>=NAV_Y && y<NAV_Y+NAV_H){
        if(x<212 && page>0)return PN_CHAPTER_STYLE_COUNT+(int)page-1;
        if(x>=472 && page+1<PN_CHAPTER_PAGES)return PN_CHAPTER_STYLE_COUNT+(int)page+1;
        return -1;
    }
    if(y>=CARD_END)return -1;
    int pitch=gallery_pitch(page);
    unsigned slot=(unsigned)(2*((y-CARD_Y)/pitch)+(x-32)/CARD_PITCH_X);
    return slot<gallery_slots(page) && (y-CARD_Y)%pitch<pitch-CARD_GAP_Y && (x-32)%CARD_PITCH_X<CARD_W?
           order[page_start[page]+slot]:-1;
}

pn_status_t pn_chapter_flow_draw(pn_pool_t *pool,pn_font_t *font,pn_frame_t *f,bool vertical,unsigned design,int y,int w,int h,pn_chapter_span_t title,bool first,uint16_t mark){
    if(!vertical)return pn_chapter_draw(font,f,design,0,y,w,h,title,first,mark);
    if(design!=PN_CHAPTER_RAIL && (!first || !pn_press_geometry(design)))return PN_OK;
    int start=y>0?y:0,end=y+h<f->width?y+h:f->width;
    if(start>=end || w<1)return PN_OK;
    pn_frame_t band={.width=w,.height=end-start,.stride=(size_t)(w+1)/2};
    band.pixels=pn_alloc_tagged(pool,PN_MEM_LAYOUT,band.stride*band.height);
    if(!band.pixels)return PN_NO_MEMORY;
    pn_frame_clear(&band,15);
    // 仅转置标题覆盖的纸面，保留印版透明区域。/ Transpose only the title band, including the underlying paper.
    for(int row=0;row<band.height;row++)for(int i=0;i<w;i++)
        pn_frame_pixel(&band,i,row,pn_frame_get(f,f->width-1-start-row,i));
    title.upright_pool=pool;
    pn_status_t result=pn_chapter_draw(font,&band,design,0,y-start,w,h,title,first,mark);
    if(result==PN_OK)for(int row=0;row<band.height;row++)for(int i=0;i<w;i++)
        pn_frame_pixel(f,f->width-1-start-row,i,pn_frame_get(&band,i,row));
    pn_free(band.pixels);return result;
}
