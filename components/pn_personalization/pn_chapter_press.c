/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_chapter_press.h"
#include <stdio.h>
#include <string.h>

// 几何数字的中心线，坐标网格 24 × 40。每段由控制点和终点定义。/ Geometric numeral centerlines on a 24 × 40 grid, with a control point and endpoint per segment.
typedef struct {
    uint8_t cx,cy,x,y;
} bend_t;
typedef struct {
    uint8_t x,y,count;
    bend_t path[12];
} numeral_t;
static const numeral_t numerals[10]={
    {12,0,6,{{24,0,24,10},{24,30,24,30},{24,40,12,40},{0,40,0,30},{0,10,0,10},{0,0,12,0}}},
    {4,8,2,{{14,0,14,0},{14,40,14,40}}},
    {0,8,5,{{0,0,12,0},{24,0,24,9},{24,15,18,21},{0,39,0,40},{24,40,24,40}}},
    {0,6,8,{{0,0,8,0},{24,0,24,9},{24,19,12,19},{7,19,7,19},{24,19,24,28},{24,40,15,40},{0,40,0,34},{0,33,0,33}}},
    {21,40,4,{{21,0,21,0},{16,0,16,0},{0,26,0,26},{24,26,24,26}}},
    {23,0,7,{{2,0,2,0},{1,20,1,20},{5,16,12,16},{24,16,24,27},{24,40,13,40},{1,40,0,33},{0,32,0,32}}},
    {21,3,8,{{18,0,13,0},{0,0,0,15},{0,30,0,30},{0,40,12,40},{24,40,24,29},{24,18,13,18},{3,18,0,24},{0,27,0,27}}},
    {0,0,2,{{24,0,24,0},{7,40,7,40}}},
    {12,19,8,{{0,19,0,9},{0,0,12,0},{24,0,24,9},{24,19,12,19},{0,19,0,30},{0,40,12,40},{24,40,24,30},{24,19,12,19}}},
    {2,37,8,{{5,40,11,40},{24,40,24,25},{24,10,24,10},{24,0,12,0},{0,0,0,11},{0,22,11,22},{21,22,24,16},{24,14,24,14}}}
};

static void draw_digit(pn_frame_t *frame,unsigned digit,float left,float top,float w,float h,float stroke,uint8_t ink,bool upright){
    // 三横笔画之间至少留下字腔，缩略图中的 3、8、9 仍可分辨。/ Preserve the apertures of 3, 8 and 9 even in compact landscape-shaped numeral boxes.
    if(stroke>h*.155f)stroke=h*.155f;
    if(stroke>w*.36f)stroke=w*.36f;
    const numeral_t *form=&numerals[digit];
    float xscale=(w-stroke)/(upright?40:24),yscale=(h-stroke)/(upright?24:40);
    left+=stroke/2;top+=stroke/2;
    float x=left+(upright?form->y:form->x)*xscale,y=top+(upright?24-form->x:form->y)*yscale;
    for(unsigned i=0;i<form->count;i++){
        const bend_t *b=&form->path[i];
        float ex=left+(upright?b->y:b->x)*xscale,ey=top+(upright?24-b->x:b->y)*yscale;
        if(b->cx==b->x && b->cy==b->y){
            pn_w_line(frame,x,y,ex,ey,stroke,ink);
        }else{
            float cx=left+(upright?b->cy:b->cx)*xscale,cy=top+(upright?24-b->cx:b->cy)*yscale,px=x,py=y;
            for(int part=1;part<=6;part++){
                float t=part/6.0f,u=1-t;
                float nx=u*u*x+2*u*t*cx+t*t*ex,ny=u*u*y+2*u*t*cy+t*t*ey;
                pn_w_line(frame,px,py,nx,ny,stroke,ink);px=nx;py=ny;
            }
        }
        x=ex;y=ey;
    }
}
static void draw_number(pn_frame_t *frame,unsigned ordinal,int x,int y,int width,int height,int weight,uint8_t ink,bool upright){
    if(width<4 || height<4)return;
    char text[8];int count=snprintf(text,sizeof text,"%02u",ordinal);
    // 多位数等比收小，保持字腔和字间距清楚。/ Shrink longer numbers proportionally to keep counters and spacing open.
    if(count>2){int fit=height*2/count;y+=(height-fit)/2;height=fit;}
    float pitch=(float)width/count,gap=pitch*0.12f,body=pitch-gap;
    float stroke=body*weight/100;
    if(stroke<1.2f)stroke=1.2f;
    for(int i=0;i<count;i++)draw_digit(frame,(unsigned)(text[i]-'0'),x+pitch*i+gap/2,y,body,height,stroke,ink,upright);
}
typedef struct {
    pn_frame_t *frame;
    int x,y,width,extra;
    const pn_press_geometry_t *plate;
    pn_pool_t *upright_pool;
} grid_t;
static int grid_y(const grid_t *g,int y){return pn_press_y(g->plate,g->width,y,g->extra);}
static void block(const grid_t *g,int x,int y,int w,int h){
    int l=pn_press_scale(x,g->width),t=grid_y(g,y);
    int width=pn_press_scale(x+w,g->width)-l,height=h<=10?pn_press_scale(h,g->width):grid_y(g,y+h)-t;
    pn_frame_rect(g->frame,g->x+l,g->y+t,width>0?width:1,height>0?height:1,0);
}
static void slash(const grid_t *g,int x1,int y1,int x2,int y2){
    pn_w_line(g->frame,g->x+pn_press_scale(x1,g->width),g->y+grid_y(g,y1),
              g->x+pn_press_scale(x2,g->width),g->y+grid_y(g,y2),g->width>=500?2:1,0);
}
typedef struct {int width,height;const uint8_t *data;} ornament_t;
#include "pn_chapter_ornaments.inc"

// 按印版的一段横向采样，仅在纸面叠墨，无整页临时画布。/ Sample a horizontal range of a plate, depositing ink on the existing paper.
static void ink_strip(pn_frame_t *frame,const ornament_t *o,int source_x,int source_w,int x,int y,int w,int h){
    if(w<=0 || h<=0 || source_w<=0)return;
    for(int row=0;row<h;row++){
        int sy=(row*2+1)*o->height/(2*h);
        for(int col=0;col<w;col++){
            int sx=source_x+(col*2+1)*source_w/(2*w);
            unsigned ink=(o->data[sy*((o->width+1)/2)+sx/2]>>((sx&1)*4))&15u;
            if(ink){int paper=pn_frame_get(frame,x+col,y+row);pn_frame_pixel(frame,x+col,y+row,(uint8_t)((paper*(15-ink)+7)/15));}
        }
    }
}
static void ornament(const grid_t *g,int x,int y,const ornament_t *small,const ornament_t *large){
    int reference=g->width<390?268:620;
    const ornament_t *o=reference==268?small:large;
    int w=(o->width*g->width+reference/2)/reference,h=(o->height*g->width+reference/2)/reference;
    ink_strip(g->frame,o,0,o->width,g->x+pn_press_scale(x,g->width),g->y+grid_y(g,y),w,h);
}
static void rule_box(const grid_t *g,int x,int y,int w,int h,int weight){
    block(g,x,y,w,weight);block(g,x,y+h-weight,w,weight);
    block(g,x,y,weight,h);block(g,x+w-weight,y,weight,h);
}
static void specimen_number(const grid_t *g,unsigned ordinal,int x,int y,int w,int h,int weight,uint8_t ink){
    draw_number(g->frame,ordinal,g->x+pn_press_scale(x,g->width),g->y+pn_press_scale(y,g->width),
                pn_press_scale(w,g->width),pn_press_scale(h,g->width),weight,ink,g->upright_pool!=NULL);
}
pn_status_t pn_plate_measure(pn_pool_t *pool,pn_font_t *font,const char *label,int *width){
    if(!pool)return pn_w_text_width(font,label,width);
    *width=0;
    for(const unsigned char *p=(const unsigned char *)label;*p;p++)if((*p&0xc0)!=0x80)*width+=font->pixels;
    return PN_OK;
}
pn_status_t pn_plate_text(pn_pool_t *pool,pn_font_t *font,pn_frame_t *frame,const char *label,int x,int baseline,int room,pn_align_t align,uint8_t ink,bool bold,bool italic){
    if(!pool)return pn_w_text_slant_ex(font,frame,label,x,baseline,room,align,ink,bold,italic);
    int size=font->pixels,used;pn_plate_measure(pool,font,label,&used);
    if(used==0)return PN_OK;
    int orig=size;
    if(room>0 && used>room){
        size=size*room/used;
        if(size<8)return PN_OK;
        pn_status_t adjusted=pn_font_size(font,size);if(adjusted!=PN_OK)return adjusted;
        pn_plate_measure(pool,font,label,&used);
    }
    if(room>used)x+=align==PN_ALIGN_CENTER?(room-used)/2:align==PN_ALIGN_RIGHT?room-used:0;
    pn_frame_t tile={.width=size,.height=size,.stride=(size_t)(size+1)/2};
    tile.pixels=pn_alloc_tagged(pool,PN_MEM_LAYOUT,tile.stride*size);
    pn_status_t s=tile.pixels?PN_OK:PN_NO_MEMORY;
    while(*label && s==PN_OK){
        size_t n=1;while(n<4 && ((unsigned char)label[n]&0xc0)==0x80)n++;
        char glyph[5]={0};memcpy(glyph,label,n);label+=n;
        int advance=0;s=pn_w_text_width(font,glyph,&advance);
        pn_frame_clear(&tile,15);
        // 字格已裁切，加粗章印的外伸笔画不能触发菜单省略号。/ The cell clips overhang; a bold seal glyph must never turn into an ellipsis.
        if(s==PN_OK)s=pn_w_text_slant_ex(font,&tile,glyph,(size-advance)/2,size*7/8,0,PN_ALIGN_LEFT,0,bold,italic);
        if(s!=PN_OK)break;
        for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++){
            unsigned shade=pn_frame_get(&tile,dx,dy);if(shade==15)continue;
            int u=x+dy,v=baseline-size*7/8+size-1-dx;
            unsigned paper=pn_frame_get(frame,u,v);
            pn_frame_pixel(frame,u,v,(uint8_t)((paper*shade+ink*(15-shade)+7)/15));
        }
        x+=size;
    }
    pn_free(tile.pixels);
    pn_status_t reset=pn_font_size(font,orig);return s==PN_OK?reset:s;
}
pn_status_t pn_chapter_print_label(pn_pool_t *pool,pn_font_t *font,pn_frame_t *frame,const char *label,int x,int baseline,int room,int pixels,pn_align_t align,int *used){
    *used=0;
    if(!label || !*label || room<=0)return PN_OK;
    int saved=font->pixels,size=pixels<8?8:pixels,measured=0;
    pn_status_t s=PN_OK;
    for(;;){
        s=pn_font_size(font,size);
        if(s==PN_OK)s=pn_plate_measure(pool,font,label,&measured);
        if(s!=PN_OK || measured<=room || size==8)break;
        int fit=size*room/measured;
        size=fit<8?8:fit;
    }
    if(s==PN_OK){
        // 章号的宽度已量定，不走菜单文字追加省略号的路径。/ The label was measured above; menu ellipsis does not apply here.
        if(align==PN_ALIGN_CENTER && measured<room)x+=(room-measured)/2;
        s=pn_plate_text(pool,font,frame,label,x,baseline,0,PN_ALIGN_LEFT,3,false,false);
        *used=measured;
    }
    pn_status_t restored=pn_font_size(font,saved);return s==PN_OK?restored:s;
}
static pn_status_t folio(pn_font_t *font,const grid_t *g,const char *label,int x,int y,int w,int h,pn_align_t align){
    int used;
    return pn_chapter_print_label(g->upright_pool,font,g->frame,label,g->x+pn_press_scale(x,g->width),g->y+pn_press_scale(y+h,g->width),
                                  pn_press_scale(w,g->width),pn_press_scale(h,g->width),align,&used);
}
static const ornament_t *art_plate(unsigned design,bool small){
    if(design==PN_CHAPTER_DRYBRUSH)return small?&drybrush_268:&drybrush_620;
    return small?&engraving_268:&engraving_620;
}
// 保留起笔的宽度，题名下的低段随字宽伸缩，上扬的线条留在末字右侧。/ Preserve the entry stroke, stretch the low run beneath the title and turn upward beyond its last glyph.
static void underprint(const grid_t *g,unsigned design,int title_end){
    const ornament_t *o=art_plate(design,g->width<390);
    bool brush=design==PN_CHAPTER_DRYBRUSH;
    int first=o->width*14/100,bend=o->width*(brush?61:59)/100;
    int left=pn_press_scale(17,g->width),head=left+pn_press_scale(114,g->width);
    int turn=title_end+pn_press_scale(25,g->width),minimum=pn_press_scale(325,g->width);
    if(turn<minimum)turn=minimum;
    int tail=turn+pn_press_scale(329,g->width),limit=g->width-pn_press_scale(14,g->width);
    if(tail>limit)tail=limit;
    int y=g->y+g->extra+pn_press_scale(brush?110:44,g->width),h=pn_press_scale(brush?120:226,g->width);
    ink_strip(g->frame,o,0,first,g->x+left,y,head-left,h);
    ink_strip(g->frame,o,first,bend-first,g->x+head,y,turn-head,h);
    ink_strip(g->frame,o,bend,o->width-bend,g->x+turn,y,tail-turn,h);
}
static pn_status_t art_opening(pn_font_t *font,const grid_t *g,unsigned design,pn_chapter_span_t title,bool numbered){
    const pn_press_geometry_t *p=pn_press_geometry(design);
    int label=(title.left*1024+g->width/2)/g->width;
    underprint(g,design,title.right);
    return numbered?folio(font,g,title.label,label,p->number_y,p->number_w,p->number_h,PN_ALIGN_LEFT):PN_OK;
}
static void fishtail(const grid_t *g,int center,int y){
    int h=pn_press_scale(17,g->width),half=pn_press_scale(22,g->width);
    for(int row=0;row<h;row++){
        int inset=half*row/h;
        pn_frame_rect(g->frame,g->x+pn_press_scale(center,g->width)-half+inset,g->y+pn_press_scale(y,g->width)+row,2*(half-inset),1,0);
    }
}
// 长题把侧章移到上方，把地纹降到末行下面，正文宽度贯穿章饰。/ For wide titles, move side marks into the head and landscape prints below the last line.
static const char *const seal_digits[]={"零","壹","贰","叁","肆","伍","陆","柒","捌","玖","拾"};
static pn_status_t wide_press(pn_font_t *font,const grid_t *g,unsigned design,int band,pn_chapter_span_t title,uint16_t mark){
    bool numbered=mark>=2 && mark!=PN_CHAPTER_PLAIN_START;
    unsigned ordinal=numbered?(unsigned)((mark&~PN_CHAPTER_KEEP_NUMBER)-2):0;
    grid_t head=*g,foot=*g;head.extra=0;foot.extra=0;foot.y+=grid_y(g,g->plate->title_bottom);
    switch(design){
        case PN_CHAPTER_FOLIO:
            block(g,3,12,4,g->plate->height-23);block(g,12,12,2,g->plate->height-15);
            block(&foot,3,23,997,3);block(&foot,12,31,988,2);break;
        case PN_CHAPTER_FISHTAIL:
            block(&head,12,23,459,2);block(&head,553,23,459,2);fishtail(&head,512,7);fishtail(&head,512,22);
            block(&foot,392,12,240,2);return folio(font,&head,title.label,12,36,1000,35,PN_ALIGN_CENTER);
        case PN_CHAPTER_DIAGONAL:slash(&foot,12,18,990,3);return PN_OK;
        case PN_CHAPTER_TYPEBLOCK:block(&head,258,10,743,8);return PN_OK;
        case PN_CHAPTER_SEAL:{
            // 长题的章印单独占一行，题名各行共用整栏。/ Place the mark in its own header so wrapped titles use the full column.
            int size=pn_press_scale(92,g->width),top=g->y+pn_press_scale(9,g->width);
            rule_box(&head,23,9,92,92,3);block(&head,29,15,80,80);
            if(numbered && ordinal<=10){
                int saved=font->pixels;
                pn_status_t s=pn_font_size(font,size*2/3<8?8:size*2/3);
                if(s==PN_OK)s=pn_plate_text(g->upright_pool,font,g->frame,seal_digits[ordinal],g->x+pn_press_scale(23,g->width),top+size*3/4,size,PN_ALIGN_CENTER,15,true,false);
                pn_status_t restored=pn_font_size(font,saved);
                if(s!=PN_OK || restored!=PN_OK)return s!=PN_OK?s:restored;
            }else if(numbered)specimen_number(&head,ordinal,36,29,65,48,12,15);
            int used=0;
            pn_status_t s=pn_chapter_print_label(g->upright_pool,font,g->frame,title.label,g->x+pn_press_scale(138,g->width),
                top+size*3/4,pn_press_scale(700,g->width),size/2,PN_ALIGN_LEFT,&used);
            int line=g->x+pn_press_scale(165,g->width)+used;
            pn_frame_rect(g->frame,line,top+size/2,g->x+g->width-line,1,8);
            return s;
        }
        case PN_CHAPTER_SPINE:return PN_OK;
        case PN_CHAPTER_RIBBON:
            pn_frame_rect(g->frame,g->x,g->y,pn_chapter_reverse_width(design,g->width),band,0);
            if(numbered)specimen_number(&head,ordinal,25,13,104,53,30,15);
            return PN_OK;
        case PN_CHAPTER_AXIAL:
            block(&head,318,45,109,3);block(&head,597,45,109,3);
            if(numbered)specimen_number(&head,ordinal,454,15,116,59,13,0);
            return PN_OK;
        case PN_CHAPTER_DRYBRUSH:{
            const ornament_t *o=art_plate(design,g->width<390);
            int h=pn_press_scale(85,g->width),w=h*o->width/o->height;
            ink_strip(g->frame,o,0,o->width,g->x+pn_press_scale(12,g->width),foot.y,w,h);break;
        }
        case PN_CHAPTER_ENGRAVED_WAVE:{
            // 保持起笔和浪头的原始纵横比，只延长中段平缓的刻线。/ Keep the entry and crest at their original aspect ratio and extend the low middle strokes.
            const ornament_t *o=art_plate(design,g->width<390);
            int start=o->width*14/100,crest=o->width*59/100;
            int h=pn_press_scale(177,g->width),w=pn_press_scale(899,g->width);
            int x=g->x+pn_press_scale(20,g->width),entry=h*start/o->height,tail=h*(o->width-crest)/o->height;
            ink_strip(g->frame,o,0,start,x,foot.y,entry,h);
            ink_strip(g->frame,o,start,crest-start,x+entry,foot.y,w-entry-tail,h);
            ink_strip(g->frame,o,crest,o->width-crest,x+w-tail,foot.y,tail,h);break;
        }
        case PN_CHAPTER_RIDGE:case PN_CHAPTER_TIDE:case PN_CHAPTER_RAIN:break;
        default:return PN_INVALID;
    }
    return folio(font,&head,title.label,design==PN_CHAPTER_FOLIO?34:12,11,970,47,PN_ALIGN_LEFT);
}
static pn_status_t press_draw(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,int band,pn_chapter_span_t title,uint16_t mark){
    const pn_press_geometry_t *p=pn_press_geometry(design);
    if(!p || width<=0)return PN_OK;
    pn_press_geometry_t broad=pn_chapter_wide_plate(design);
    if(title.wide)p=&broad;
    int extra=band-pn_press_scale(p->height,width);if(extra<0)extra=0;
    if(design>=PN_CHAPTER_OPEN_FRAME || design==PN_CHAPTER_FAULT || design==PN_CHAPTER_TICKET)
        return pn_chapter_graphic_draw(font,frame,design,x,y,width,extra,title,mark);
    bool numbered=mark>=2 && mark!=PN_CHAPTER_PLAIN_START;
    if(pn_chapter_art_plate(design) && (mark&PN_CHAPTER_KEEP_NUMBER))numbered=false;
    unsigned ordinal=numbered?(unsigned)((mark&~PN_CHAPTER_KEEP_NUMBER)-2):0;
    grid_t g={frame,x,y,width,extra,p,title.upright_pool};
    if(title.wide)return wide_press(font,&g,design,band,title,mark);
    // 章印与数字只移动，不拉伸其笔画。/ Translate seals and numberforms without distorting their strokes.
    grid_t side=g;side.extra=0;side.y+=extra/2;
    if(design==PN_CHAPTER_FISHTAIL){
        block(&g,32,31,441,2);block(&g,551,31,441,2);fishtail(&g,512,14);fishtail(&g,512,29);
        block(&g,390,210,244,2);
        return folio(font,&g,title.label,32,43,960,37,PN_ALIGN_CENTER);
    }
    switch(design){
        case PN_CHAPTER_RIDGE:
            ornament(&side,602,100,&ridge_268,&ridge_620);break;
        case PN_CHAPTER_TIDE:
            {
                grid_t foot=g;foot.y+=extra;foot.extra=0;
                int top=title.right>pn_press_scale(680,width)?152:108;
                ornament(&foot,500,top,&tide_268,&tide_620);break;
            }
        case PN_CHAPTER_RAIN:
            ornament(&g,716,36,&corner_eave_268,&corner_eave_620);break;
        case PN_CHAPTER_DRYBRUSH:case PN_CHAPTER_ENGRAVED_WAVE:
            return art_opening(font,&g,design,title,numbered);
        case PN_CHAPTER_FOLIO:
            block(&g,27,25,4,177);block(&g,36,25,2,177);block(&g,27,202,920,3);block(&g,36,210,911,2);break;
        case PN_CHAPTER_SEAL:
            rule_box(&side,40,35,135,132,4);block(&side,47,42,121,118);
            block(&g,234,173,91,3);
            if(numbered && ordinal<=10){
                int saved=font->pixels,px=pn_press_scale(93,width);if(px<8)px=8;
                const char *number=seal_digits[ordinal];
                pn_status_t s=pn_font_size(font,px);
                if(s==PN_OK)s=pn_plate_text(g.upright_pool,font,frame,number,x+pn_press_scale(48,width),side.y+pn_press_scale(135,width),
                                          pn_press_scale(119,width),PN_ALIGN_CENTER,15,true,false);
                pn_status_t restored=pn_font_size(font,saved);return s==PN_OK?restored:s;
            }
            if(numbered)specimen_number(&side,ordinal,59,64,96,67,14,15);
            return PN_OK;
        case PN_CHAPTER_SPINE:
            block(&g,152,18,3,166);block(&g,160,18,2,166);
            block(&side,29,48,92,2);block(&side,29,147,92,2);
            if(numbered)specimen_number(&side,ordinal,37,69,80,55,14,0);
            return PN_OK;
        case PN_CHAPTER_RIBBON:
            pn_frame_rect(frame,x,y,pn_chapter_reverse_width(design,width),band,0);
            if(numbered)specimen_number(&g,ordinal,p->number_x,p->number_y,p->number_w,p->number_h,34,15);
            return PN_OK;
        case PN_CHAPTER_DIAGONAL:
            if(numbered)specimen_number(&side,ordinal,720,16,245,186,38,0);
            // 在章号内部切出斜缝，底线顺势收尖。/ Carry a tapered underline into the diagonal cut through the number.
            pn_w_line(frame,x+pn_press_scale(712,width),side.y+pn_press_scale(165,width),x+pn_press_scale(979,width),side.y+pn_press_scale(75,width),width/150.0f,15);
            slash(&g,29,196,658,176);return PN_OK;
        case PN_CHAPTER_TYPEBLOCK:
            if(numbered && ordinal<100){
                int w=pn_press_scale(147,width),h=pn_press_scale(139,width);
                draw_digit(frame,ordinal/10,x+pn_press_scale(15,width),side.y+pn_press_scale(10,width),w,h,w*.38f,0,g.upright_pool!=NULL);
                draw_digit(frame,ordinal%10,x+pn_press_scale(160,width),side.y+pn_press_scale(81,width),w,h,w*.38f,0,g.upright_pool!=NULL);
            }else if(numbered)specimen_number(&side,ordinal,19,35,300,146,30,0);
            block(&g,381,34,579,10);return PN_OK;
        case PN_CHAPTER_AXIAL:
            block(&g,323,46,97,3);block(&g,604,46,97,3);
            if(numbered)specimen_number(&g,ordinal,454,17,116,59,13,0);
            return PN_OK;
        default:return PN_OK;
    }
    return numbered?folio(font,&g,title.label,p->number_x,p->number_y,p->number_w+74,p->number_h,PN_ALIGN_LEFT):PN_OK;
}
/// 将原版侧饰等比印到分页器已为它让出的区域内。/ Print the original side ornament into exactly the rectangle excluded by the paginator.
static pn_status_t side_impression(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,const pn_chapter_float_t *f,uint16_t mark){
    int w=pn_press_scale(f->w,width),h=pn_press_scale(f->h,width);
    int scale=w*1024/f->sw,fit=h*1024/f->sh;if(scale>fit)scale=fit;
    if(scale<=0)return PN_OK;
    x+=pn_press_scale(f->x,width);y+=pn_press_scale(f->y,width);
    int left=x>0?(x&~1):0,top=y>0?y:0;
    int right=x+w<frame->width?x+w:frame->width,bottom=y+h<frame->height?y+h:frame->height;
    if(left>=right || top>=bottom)return PN_OK;
    pn_frame_t clip={frame->pixels+top*frame->stride+left/2,right-left,bottom-top,frame->stride};
    int ox=x-left+(w-pn_press_scale(f->sw,scale))/2-pn_press_scale(f->sx,scale);
    int oy=y-top+(h-pn_press_scale(f->sh,scale))/2-pn_press_scale(f->sy,scale);
    pn_chapter_span_t sample={0};
    if(design==PN_CHAPTER_OPEN_FRAME)sample.right=pn_press_scale(600,scale);
    return press_draw(font,&clip,design,ox,oy,scale,pn_press_scale(pn_press_geometry(design)->height,scale),sample,mark);
}
pn_status_t pn_chapter_press_draw(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,int band,pn_chapter_span_t title,uint16_t mark){
    pn_status_t s=press_draw(font,frame,design,x,y,width,band,title,mark);
    if(pn_chapter_split_numeral(design))return s;
    for(unsigned side=0;title.wide && side<2 && s==PN_OK;side++){
        const pn_chapter_float_t *f=pn_chapter_float(design,side!=0);
        if(f)s=side_impression(font,frame,design,x,y,width,f,mark);
    }
    return s;
}
pn_status_t pn_chapter_press_sample(pn_font_t *font,pn_frame_t *frame,const pn_style_t *style,int x,int y,int width,int px,int available,bool center,int *height){
    const pn_press_geometry_t *plate=pn_press_geometry(style->chapter_style);
    *height=0;
    bool proof=center || available<=160;
    if(proof){
        int maximum=(available-4)*1024/plate->height;
        if(width>maximum){x+=(width-maximum)/2;width=maximum;}
        if(width<32)return PN_OK;
    }
    if(!proof)px=pn_style_press_pixels(style,px);
    pn_status_t s=pn_font_size(font,px);
    int measured=0;
    if(s==PN_OK)s=pn_w_text_width(font,"山中来信",&measured);
    if(s==PN_OK && proof && measured>0){
        int fitted=px*pn_press_scale(plate->title_width,width)/measured;
        px=fitted<8?8:fitted>128?128:fitted;
        s=pn_font_size(font,px);
    }
    int ascent=0,descent=0,line=0,span=0;
    pn_chapter_insets_t box={0};
    // 用实际字体度量把样本放入卡片，即使字体的上升部高于母版。/ Fit the specimen using live font metrics, including ascenders taller than the master.
    for(;;){
        if(s==PN_OK)s=pn_font_vertical(font,&ascent,&descent);
        if(s==PN_OK)s=pn_w_text_width(font,"山中来信",&measured);
        if(s!=PN_OK)return s;
        line=ascent+descent;box=pn_press_opening(plate,width,ascent,line);
        span=width-box.left-box.right;
        int needed=box.top+line+box.bottom;
        if((needed<=available && measured<=span) || px<=8)break;
        int fit=needed>available?px*available/needed:px;
        if(measured>span && fit>px*span/measured)fit=px*span/measured;
        px=fit>=px?px-1:fit<8?8:fit;
        s=pn_font_size(font,px);
    }
    // 设置预览和正文使用相同的题名栏与反白边界。/ The preview wraps in the same bay and knockout area as the reader.
    static const char sample[]="山中来信";
    char rows[4][sizeof sample];int widths[4],count=0;
    for(int begin=0;begin<4;){
        int end=4;
        for(;;end--){
            int bytes=3*(end-begin);
            memcpy(rows[count],sample+3*begin,(size_t)bytes);rows[count][bytes]=0;
            s=pn_w_text_width(font,rows[count],&widths[count]);
            if(s!=PN_OK)return s;
            if(widths[count]<=span || end==begin+1)break;
        }
        count++;begin=end;
    }
    int used=box.top+line*count+box.bottom;
    if(used>available)return PN_OK;
    if(center)y+=(available-used)/2;
    uint8_t alignment=pn_chapter_alignment(style->chapter_style,style->chapter_align);
    pn_align_t align=alignment==2?PN_ALIGN_CENTER:alignment==3?PN_ALIGN_RIGHT:PN_ALIGN_LEFT;
    pn_chapter_span_t title={.label="第三章",.first_baseline=box.top+ascent,.first_pixels=px};
    for(int i=0;i<count;i++){
        int left=box.left+(align==PN_ALIGN_CENTER?(span-widths[i])/2:align==PN_ALIGN_RIGHT?span-widths[i]:0);
        pn_chapter_span_add(&title,left*64,widths[i]*64);
    }
    s=pn_chapter_press_draw(font,frame,style->chapter_style,x,y,width,used,title,5);
    int reverse=pn_chapter_reverse_width(style->chapter_style,width);
    for(int i=0;i<count && s==PN_OK;i++){
        int baseline=y+box.top+ascent+i*line;
        s=pn_w_text_slant_ex(font,frame,rows[i],x+box.left,baseline,span,align,PN_UI_INK,style->chapter_bold,style->chapter_italic);
        if(s==PN_OK && reverse){
            pn_frame_t clip=*frame;if(clip.width>x+reverse)clip.width=x+reverse;
            s=pn_w_text_slant_ex(font,&clip,rows[i],x+box.left,baseline,span,align,15,style->chapter_bold,style->chapter_italic);
        }
    }
    if(s==PN_OK)*height=used;
    return s;
}
