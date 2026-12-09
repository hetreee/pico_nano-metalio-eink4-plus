/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_chapter_press.h"
#include <stdio.h>

// 统一使用 1024 单位栏宽；字与线直接排进当前纸面。/ Set live type and rules on the current paper in a 1024-unit column.
typedef struct {
    pn_font_t *font;
    pn_frame_t frame;
    int x,y,w,extra;
    const pn_press_geometry_t *plate;
    pn_pool_t *upright_pool;
    char number[8];
    pn_status_t status;
} graphic_t;

static int px(const graphic_t *g,int units){return pn_press_scale(units,g->w);}
static int py(const graphic_t *g,int units){return pn_press_y(g->plate,g->w,units,g->extra);}
static void rule(graphic_t *g,int x1,int y1,int x2,int y2,int weight,uint8_t gray){
    float stroke=weight*(float)g->w/1024;
    pn_w_line(&g->frame,g->x+px(g,x1),g->y+py(g,y1),g->x+px(g,x2),g->y+py(g,y2),stroke<1?1:stroke,gray);
}
static void slab(graphic_t *g,int x,int y,int w,int h,uint8_t gray){
    int left=px(g,x),top=py(g,y),width=px(g,x+w)-left,height=h<=10?px(g,h):py(g,y+h)-top;
    pn_frame_rect(&g->frame,g->x+left,g->y+top,width>0?width:1,height>0?height:1,gray);
}
// 斜边以扫描行填充，用于叠影、箭头和菱形。/ Fill trapezoids by scanline for shadows, arrows and diamonds.
static void taper(graphic_t *g,int top,int bottom,int left1,int right1,int left2,int right2,uint8_t ink){
    int y1=py(g,top),y2=py(g,bottom),rows=y2-y1;
    if(rows<1)return;
    int a=px(g,left1),b=px(g,right1),da=px(g,left2)-a,db=px(g,right2)-b;
    for(int i=0;i<rows;i++){
        int l=a+da*(2*i+1)/(2*rows),r=b+db*(2*i+1)/(2*rows);
        if(r>l)pn_frame_rect(&g->frame,g->x+l,g->y+y1+i,r-l,1,ink);
    }
}
static void diamond(graphic_t *g,int x,int y,int radius,uint8_t ink){
    taper(g,y-radius,y,x,x,x-radius,x+radius,ink);
    taper(g,y,y+radius,x-radius,x+radius,x,x,ink);
}
static void disc(graphic_t *g,int x,int y,int r,uint8_t ink){
    pn_w_dot(&g->frame,g->x+px(g,x),g->y+px(g,y),px(g,r),ink);
}
static void draw_number(graphic_t *g,int x,int baseline,int width,int em,uint8_t gray,bool bold,bool italic){
    if(!g->number[0] || g->status!=PN_OK)return;
    int size=px(g,em),room=px(g,width);
    if(size<7 || room<8)return;
    size=size>128?128:size<8?8:size;
    g->status=pn_font_size(g->font,size);
    int measured=0;
    if(g->status==PN_OK)g->status=pn_plate_measure(g->upright_pool,g->font,g->number,&measured);
    if(g->status==PN_OK && measured>room){
        int fit=size*room/measured;
        if(fit<8)return;
        g->status=pn_font_size(g->font,fit);
    }
    if(g->status==PN_OK)g->status=pn_plate_text(g->upright_pool,g->font,&g->frame,g->number,g->x+px(g,x),g->y+px(g,baseline),
                                                     room,PN_ALIGN_CENTER,gray,bold,italic);
}
static void circled(graphic_t *g,int x,int y,int r){
    disc(g,x,y,r,1);
    pn_w_ring(&g->frame,g->x+px(g,x),g->y+px(g,y),px(g,r-7),g->w>=420?1.8f:1.0f,15);
    draw_number(g,x-r+13,y+r/3,2*r-26,r*11/10,15,false,false);
}
static void arrows(graphic_t *g,int x,int y,int r){
    for(int i=0;i<3;i++,x+=r+5){
        taper(g,y-r,y,x+r,x+r,x,x+r,15);
        taper(g,y,y+r,x,x+r,x+r,x+r,15);
    }
}
// 两次印同一字形，共用字源、字级、横坐标和基线，只裁去中间一条纸缝。/ Print the same numeral at one origin and baseline through two clips, leaving a narrow paper gap.
static void cut_number(graphic_t *g,int x,int room,int size,int center,int gap){
    if(!g->number[0] || room<8)return;
    if(size>128)size=128;
    if(size<8)size=8;
    int measured=0;
    for(;;){
        g->status=pn_font_size(g->font,size);
        if(g->status==PN_OK)g->status=pn_plate_measure(g->upright_pool,g->font,g->number,&measured);
        if(g->status!=PN_OK)return;
        if(measured<=room)break;
        if(size==8)return;
        int fit=size*room/measured;
        size=fit<8?8:fit;
    }
    // 以完整章号的实际宽度居中，两半都直接印整串数字。/ Center the measured, complete ordinal and paint it in both clips without label truncation.
    x+=(room-measured)/2;
    int baseline=center+(size*3+4)/8;
    int upper=center-gap/2,lower=upper+gap;
    pn_frame_t clip=g->frame;
    if(upper>0){
        if(clip.height>upper)clip.height=upper;
        g->status=pn_plate_text(g->upright_pool,g->font,&clip,g->number,x,baseline,0,PN_ALIGN_LEFT,1,true,false);
    }
    if(g->status!=PN_OK || lower>=g->frame.height)return;
    if(lower<0)lower=0;
    clip=g->frame;clip.pixels+=(size_t)lower*clip.stride;clip.height-=lower;
    g->status=pn_plate_text(g->upright_pool,g->font,&clip,g->number,x,baseline-lower,0,PN_ALIGN_LEFT,1,true,false);
}

// 以题名首行的字面中线为基准，字号变化和换行都不改变章号与首行的关系。/ Anchor the number and its rules to the first title line at every size.
static void split_heading(graphic_t *g,unsigned design,pn_chapter_span_t title){
    bool fault=design==PN_CHAPTER_FAULT;
    const pn_press_geometry_t *plate=pn_press_geometry(design);
    int em=title.first_pixels?title.first_pixels:px(g,plate->title_bottom-plate->title_top);
    int mid=title.first_pixels?title.first_baseline-(em*3+4)/8:px(g,(plate->title_top+plate->title_bottom)/2);
    int left=plate->number_x,right=left+plate->number_w;
    if(title.wide){
        const pn_chapter_float_t *box=pn_chapter_float(design,false);
        left=box->x;right=box->x+box->w-(fault?0:47);
    }
    int size=(em*(fault?8:7)+2)/5;
    int gap=(size+15)/30;if(gap<1)gap=1;
    cut_number(g,g->x+px(g,left),px(g,right)-px(g,left),size,g->y+mid,gap);
    if(fault){
        int y=g->y+mid-em/2-(em+9)/10;
        if(y<g->y+1)y=g->y+1;
        pn_frame_rect(&g->frame,g->x+title.left,y,px(g,103),g->w>=500?2:1,3);
    }else{
        int thickness=px(g,5);if(thickness<1)thickness=1;
        int y=g->y+mid-thickness/2;
        pn_frame_rect(&g->frame,g->x+px(g,right+9),y,px(g,36),thickness,1);
        int end=title.wide?px(g,pn_chapter_float(design,true)->x):title.right+px(g,16);
        pn_frame_rect(&g->frame,g->x+end,y,px(g,46),thickness,1);
    }
}
// 题签的上边线为章号留出开口，第二层纸只露出右侧和下缘。/ The ordinal interrupts the top rule; the offset sheet shows along the right and bottom.
static void ticket(graphic_t *g,int right,int bottom,bool wide){
    int left=wide?5:35,top=45,back=13;
    int gap_left=69,gap_right=186;
    rule(g,left,top,g->number[0]?gap_left:right,top,3,1);
    if(g->number[0]){
        rule(g,gap_right,top,right,top,3,1);
        draw_number(g,gap_left+4,70,gap_right-gap_left-8,67,1,true,false);
    }
    rule(g,left,top,left,bottom,3,1);rule(g,left,bottom,right,bottom,3,1);rule(g,right,bottom,right,top,3,1);
    rule(g,right,top+back,right+back,top+back,3,6);rule(g,right+back,top+back,right+back,bottom+back,3,6);
    rule(g,right+back,bottom+back,left+back,bottom+back,3,6);rule(g,left+back,bottom+back,left+back,bottom,3,6);
}
// 题框只占用页缘，数字、箭头与短饰线在独立章号行内排版。/ Keep frames at the page edges and graphic marks within a separate ordinal row.
static void wide_graphic(graphic_t *g,unsigned design,pn_chapter_span_t title){
    graphic_t head=*g,foot=*g;head.extra=0;foot.extra=0;foot.y+=py(g,g->plate->title_bottom);
    int bottom=g->plate->height-14,used=0;
    switch(design){
        case PN_CHAPTER_TICKET:ticket(g,988,bottom,true);break;
        case PN_CHAPTER_RISING_SLASH:break;
        case PN_CHAPTER_OPEN_FRAME:
            rule(g,5,13,5,bottom,9,11);rule(g,14,8,14,bottom-5,4,1);
            rule(&head,14,8,215,39,4,1);rule(&head,215,39,215,51,3,1);
            rule(&foot,14,17,215,2,4,1);break;
        case PN_CHAPTER_RAISED_LABEL:{
            int limit=head.y+px(&head,56);
            if(limit<head.frame.height)head.frame.height=limit;
            draw_number(&head,362,76,278,95,4,true,true);
            rule(g,32,56,971,56,4,1);rule(g,971,56,991,68,4,1);rule(g,991,68,979,bottom,4,1);
            rule(g,979,bottom,7,bottom,4,1);rule(g,7,bottom,32,56,4,1);
            rule(g,982,bottom+8,8,bottom+8,5,9);break;
        }
        case PN_CHAPTER_ARROW_BAND:
            rule(g,565,12,1019,12,3,4);rule(g,1019,12,1019,bottom+5,3,4);rule(g,1019,bottom+5,544,bottom+5,3,4);
            slab(&head,3,58,1007,3,1);slab(g,3,67,1007,bottom-67,1);
            g->status=pn_chapter_print_label(g->upright_pool,g->font,&g->frame,title.label,g->x+px(g,27),g->y+px(g,48),
                                             px(g,750),px(g,45),PN_ALIGN_LEFT,&used);
            break;
        case PN_CHAPTER_CROSS_RULE:
            rule(&foot,8,11,1004,11,3,3);slab(&foot,908,8,96,7,1);break;
        case PN_CHAPTER_ROUND_BADGE:
            rule(&foot,4,25,92,25,3,3);rule(&foot,92,25,126,35,3,3);rule(&foot,126,35,126,25,3,3);rule(&foot,126,25,1002,25,3,3);
            for(int i=0;i<3;i++)disc(&foot,924+i*31,9,6,2);
            break;
        case PN_CHAPTER_DIAMOND_TAB:{
            g->status=pn_chapter_print_label(g->upright_pool,g->font,&g->frame,title.label,g->x+px(g,12),g->y+px(g,64),
                                             px(g,890),px(g,49),PN_ALIGN_LEFT,&used);
            int end=(title.right*1024+g->w/2)/g->w;
            for(int i=0;i<7;i++){
                int l=14+(end-14)*i/7,r=14+(end-14)*(i+1)/7;
                taper(&foot,8,17,l,r,l-6,r-6,(uint8_t)(6+i));
            }
            break;
        }
        default:g->status=PN_INVALID;
    }
    if(head.status!=PN_OK)g->status=head.status;
}
pn_status_t pn_chapter_graphic_draw(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,int extra,pn_chapter_span_t title,uint16_t mark){
    graphic_t g={.upright_pool=title.upright_pool,.font=font,.frame=*frame,.x=x,.y=y,.w=width,.extra=extra,.plate=pn_press_geometry(design),.status=PN_OK};
    if(mark>=2 && mark!=PN_CHAPTER_PLAIN_START)snprintf(g.number,sizeof g.number,"%02u",(unsigned)((mark&~PN_CHAPTER_KEEP_NUMBER)-2));
    int saved=font->pixels;
    int end=(title.right*1024+width/2)/width;
    graphic_t side=g;side.extra=0;side.y+=extra/2;
    pn_press_geometry_t broad=pn_chapter_wide_plate(design);
    if(pn_chapter_split_numeral(design)){
        split_heading(&g,design,title);
    }else if(title.wide){
        g.plate=&broad;wide_graphic(&g,design,title);
    }else if(design==PN_CHAPTER_DIAMOND_TAB){
        const pn_press_geometry_t *p=g.plate;
        int used=0,left=(title.left*1024+width/2)/width;
        diamond(&side,95,109,58,2);diamond(&side,131,147,38,15);diamond(&side,137,151,29,7);
        g.status=pn_chapter_print_label(g.upright_pool,font,frame,title.label,x+px(&g,left),y+px(&g,p->number_y+p->number_h),
                                        px(&g,1000-left),px(&g,p->number_h),PN_ALIGN_LEFT,&used);
        int tail=end+18;
        for(int i=0;i<7;i++){
            int l=left+(tail-left)*i/7,r=left+(tail-left)*(i+1)/7;
            taper(&g,190,200,l,r,l-8,r-8,(uint8_t)(6+i));
        }
    }else switch(design){
        case PN_CHAPTER_TICKET:{
            int right=end+69;
            if(right<328)right=328;
            if(right>974)right=974;
            ticket(&g,right,178,false);break;
        }
        case PN_CHAPTER_OPEN_FRAME:
            rule(&g,56,18,56,216,13,11);rule(&g,56,216,275,183,8,11);
            rule(&g,67,11,67,205,5,1);rule(&g,67,11,280,43,4,1);rule(&g,280,43,280,57,3,1);
            rule(&g,67,205,280,174,4,1);rule(&g,280,174,280,160,3,1);
            draw_number(&side,end+35,145,102,78,0,true,false);
            break;
        case PN_CHAPTER_RISING_SLASH:
            draw_number(&side,34,157,267,178,1,false,false);
            rule(&g,246,208,438,13,3,6);break;
        case PN_CHAPTER_RAISED_LABEL:{
            int height=g.frame.height,lip=y+px(&g,74);
            if(g.frame.height>lip)g.frame.height=lip;
            draw_number(&g,358,96,277,126,4,true,true);
            g.frame.height=height;
            taper(&g,193,205,105,890,102,887,9);
            taper(&g,97,193,918,931,892,904,9);
            rule(&g,146,74,891,74,5,1);rule(&g,891,74,914,86,5,1);rule(&g,914,86,922,101,5,1);
            rule(&g,922,101,893,190,5,1);rule(&g,893,190,108,190,5,1);rule(&g,108,190,146,74,5,1);
            rule(&g,150,134,179,134,2,5);rule(&g,852,134,879,134,2,5);break;
        }
        case PN_CHAPTER_ARROW_BAND:{
            // 章号在上，白箭头贴近墨带右缘，题名在二者之间换行。/ Keep the ordinal above and the white arrows at the band edge, clear of the wrapping title.
            int used=0;
            g.status=pn_chapter_print_label(g.upright_pool,font,frame,title.label,x+px(&g,45),y+px(&g,51),px(&g,480),px(&g,48),PN_ALIGN_LEFT,&used);
            rule(&g,562,29,980,29,3,4);rule(&g,980,29,980,210,3,4);rule(&g,980,210,560,210,3,4);
            slab(&g,35,65,908,4,1);slab(&g,35,76,908,116,1);
            arrows(&side,866,134,12);
            break;
        }
        case PN_CHAPTER_CROSS_RULE:
            draw_number(&side,41,110,185,123,1,false,false);
            rule(&g,251,17,251,159,3,4);slab(&g,247,19,8,59,1);
            rule(&g,35,132,956,132,3,3);slab(&g,868,129,88,7,1);break;
        case PN_CHAPTER_ROUND_BADGE:
            circled(&side,118,84,66);
            rule(&g,31,159,114,159,3,3);rule(&g,114,159,153,171,3,3);rule(&g,153,171,153,159,3,3);rule(&g,153,159,948,159,3,3);
            for(int i=0;i<3;i++)pn_w_dot(&g.frame,g.x+px(&g,866+i*32),g.y+py(&g,137),px(&g,8),2);
            break;
        default:g.status=PN_INVALID;break;
    }
    pn_status_t restored=pn_font_size(font,saved);if(side.status!=PN_OK)return side.status;
    return g.status==PN_OK?restored:g.status;
}
