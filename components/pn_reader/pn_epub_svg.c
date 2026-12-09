/* SPDX-License-Identifier: Apache-2.0
 * 独立 SVG 章节的静态灰阶绘制，使用出版物流和受限工作区。
 * Static grayscale SVG chapters using publication streams and bounded scratch space. */
#include "pn_epub_image.h"
#include "pn_widgets.h"
#include "pn_cancel.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SVG_NS "http://www.w3.org/2000/svg|"
typedef struct {int fill,stroke;float width,size;bool hidden;} paint_t;
typedef struct {
    pn_pool_t *pool;pn_image_info_t info;pn_frame_t canvas;pn_font_t font;
    paint_t paint[PN_XML_DEPTH_MAX+1];unsigned depth,text_depth,work;
    float ox,oy,scale,tx,ty;char label[512];size_t length;
} svg_t;
static const char *attribute(const char *const *a,const char *key){
    for(;*a;a+=2)if(!strcmp(*a,key))return a[1];
    return NULL;
}
static void space(const char **p){while(**p && (isspace((unsigned char)**p) || **p==','))(*p)++;}
static bool number(const char **p,float *out){
    space(p);char *end;float v=strtof(*p,&end);
    if(end==*p || !isfinite(v) || fabsf(v)>32768)return false;
    *p=end;*out=v;return true;
}
static bool length(const char *s,float def,float *v){
    if(!s){*v=def;return true;}
    return number(&s,v) && (!*s || !strcmp(s,"px"));
}
static int grey(const char *s,int previous){
    if(!s)return previous;
    if(!strcmp(s,"none") || !strcmp(s,"transparent"))return -1;
    if(!strcmp(s,"black"))return 0;
    if(!strcmp(s,"white"))return 15;
    if(!strcmp(s,"gray") || !strcmp(s,"grey"))return 8;
    if(*s=='#'){
        size_t n=strlen(++s);if(n!=3 && n!=6)return previous;
        for(size_t i=0;i<n;i++)if(!isxdigit((unsigned char)s[i]))return previous;
        unsigned rgb=(unsigned)strtoul(s,NULL,16),r,g,b;
        if(n==3){r=((rgb>>8)&15)*17;g=((rgb>>4)&15)*17;b=(rgb&15)*17;}
        else{r=rgb>>16;g=(rgb>>8)&255;b=rgb&255;}
        return (int)((299*r+587*g+114*b+8500)/17000);
    }
    return previous;
}
static pn_status_t dimensions(svg_t *s,const char *const *a){
    float x=0,y=0,vw=0,vh=0,w,h;
    const char *vb=attribute(a,"viewBox");
    if(vb && (!number(&vb,&x) || !number(&vb,&y) || !number(&vb,&vw) || !number(&vb,&vh) || vw<=0 || vh<=0))return PN_UNSUPPORTED;
    if(!length(attribute(a,"width"),vb?vw:300,&w) || !length(attribute(a,"height"),vb?vh:150,&h) || w<1 || h<1)return PN_UNSUPPORTED;
    s->info=(pn_image_info_t){.kind=PN_IMAGE_SVG,.width=(uint32_t)ceilf(w),.height=(uint32_t)ceilf(h)};
    if(!vb){vw=w;vh=h;}
    s->scale=fminf(s->canvas.width/vw,s->canvas.height/vh);
    s->ox=(s->canvas.width-vw*s->scale)/2-x*s->scale;
    s->oy=(s->canvas.height-vh*s->scale)/2-y*s->scale;
    return PN_OK;
}
static bool charge(svg_t *s,float x,float y,float w,float h){
    if(!isfinite(x) || !isfinite(y) || fabsf(x)>8192 || fabsf(y)>8192 || !(w>=0 && w<8192 && h>=0 && h<8192))return false;
    unsigned cost=(unsigned)(w+6)*(unsigned)(h+6);
    if(cost>12000000u-s->work)return false;
    s->work+=cost;return true;
}
static pn_status_t line(svg_t *s,const paint_t *p,float x,float y,float nx,float ny){
    if(p->stroke<0 || p->width<=0 || !s->canvas.pixels)return PN_OK;
    float thick=p->width*s->scale,x0=s->ox+x*s->scale,y0=s->oy+y*s->scale;
    float x1=s->ox+nx*s->scale,y1=s->oy+ny*s->scale;
    if(!charge(s,x0,y0,fabsf(x1-x0)+thick,fabsf(y1-y0)+thick))return PN_LIMIT;
    pn_w_line(&s->canvas,x0,y0,x1,y1,thick,(uint8_t)p->stroke);return PN_OK;
}
static pn_status_t stroke_path(svg_t *s,const paint_t *p,const char *data){
    if(!data)return PN_CORRUPT;
    // 可重排阅读器的矢量子集支持直线轮廓；拒绝未实现的曲线和填充。/ This static subset supports stroked straight paths; reject unsupported curves and fills.
    if(p->fill>=0)return PN_UNSUPPORTED;
    char cmd=0;float x=0,y=0,mx=0,my=0;unsigned count=0;
    for(space(&data);*data;space(&data)){
        if(++count>4096)return PN_LIMIT;
        if(isalpha((unsigned char)*data))cmd=*data++;
        bool relative=islower((unsigned char)cmd)!=0;int op=toupper((unsigned char)cmd);
        float nx=x,ny=y;
        if(op=='Z'){nx=mx;ny=my;cmd=0;}
        else{
            if(op!='M' && op!='L' && op!='V' && op!='H')return PN_UNSUPPORTED;
            if(op!='V'){if(!number(&data,&nx))return PN_CORRUPT;if(relative)nx+=x;}
            if(op!='H'){if(!number(&data,&ny))return PN_CORRUPT;if(relative)ny+=y;}
        }
        if(fabsf(nx)>32768 || fabsf(ny)>32768)return PN_LIMIT;
        if(op=='M'){mx=nx;my=ny;cmd=relative?'l':'L';}
        else{pn_status_t st=line(s,p,x,y,nx,ny);if(st!=PN_OK)return st;}
        x=nx;y=ny;
    }
    return PN_OK;
}
static pn_status_t svg_start(void *ctx,const char *name,const char *const *a){
    svg_t *s=ctx;if(++s->depth>PN_XML_DEPTH_MAX)return PN_LIMIT;
    paint_t *p=&s->paint[s->depth];*p=s->paint[s->depth-1];
    const char *display=attribute(a,"display");
    if(display && !strcmp(display,"none"))p->hidden=true;
    if(p->hidden)return PN_OK;
    if(s->depth==1 && strcmp(name,SVG_NS "svg"))return PN_CORRUPT;
    if(strncmp(name,SVG_NS,sizeof SVG_NS-1)){p->hidden=true;return PN_OK;}
    name+=sizeof SVG_NS-1;
    if(!strcmp(name,"defs") || !strcmp(name,"metadata") || !strcmp(name,"title") || !strcmp(name,"desc") || !strcmp(name,"script")){p->hidden=true;return PN_OK;}
    if(attribute(a,"transform") || attribute(a,"style"))return PN_UNSUPPORTED;
    p->fill=grey(attribute(a,"fill"),p->fill);p->stroke=grey(attribute(a,"stroke"),p->stroke);
    if(!length(attribute(a,"stroke-width"),p->width,&p->width) || !length(attribute(a,"font-size"),p->size,&p->size))return PN_UNSUPPORTED;
    if(s->depth==1)return dimensions(s,a);
    if(!strcmp(name,"g"))return PN_OK;
    if(!strcmp(name,"path"))return stroke_path(s,p,attribute(a,"d"));
    if(!strcmp(name,"circle")){
        float x,y,r;
        if(!length(attribute(a,"cx"),0,&x) || !length(attribute(a,"cy"),0,&y) || !length(attribute(a,"r"),0,&r) || r<0)return PN_UNSUPPORTED;
        x=s->ox+x*s->scale;y=s->oy+y*s->scale;r*=s->scale;
        if(s->canvas.pixels && r>0){
            float w=fmaxf(0,p->width*s->scale);if(!charge(s,x,y,2*r+w,2*r+w))return PN_LIMIT;
            if(p->fill>=0)pn_w_dot(&s->canvas,x,y,r,(uint8_t)p->fill);
            if(p->stroke>=0 && w>0)pn_w_ring(&s->canvas,x,y,r,w,(uint8_t)p->stroke);
        }
        return PN_OK;
    }
    if(!strcmp(name,"text") && !s->text_depth){
        if(!length(attribute(a,"x"),0,&s->tx) || !length(attribute(a,"y"),0,&s->ty))return PN_UNSUPPORTED;
        s->text_depth=s->depth;s->length=0;return PN_OK;
    }
    if(!strcmp(name,"tspan") && s->text_depth && !attribute(a,"x") && !attribute(a,"y"))return PN_OK;
    return PN_UNSUPPORTED;
}
static pn_status_t svg_text(void *ctx,const char *value,size_t n){
    svg_t *s=ctx;if(!s->text_depth || s->paint[s->depth].hidden)return PN_OK;
    if(n>=sizeof s->label-s->length)return PN_LIMIT;
    memcpy(s->label+s->length,value,n);s->length+=n;return PN_OK;
}
static pn_status_t svg_end(void *ctx,const char *name){
    (void)name;svg_t *s=ctx;paint_t p=s->paint[s->depth];
    if(s->text_depth==s->depth){
        s->text_depth=0;s->label[s->length]=0;
        float fx=s->ox+s->tx*s->scale,fy=s->oy+s->ty*s->scale;
        if(s->canvas.pixels && p.fill>=0 && fx>=0 && fx<s->canvas.width && fy>=0 && fy<s->canvas.height){
            int size=(int)fminf(128,fmaxf(8,roundf(p.size*s->scale)));
            pn_status_t st;
            if(!s->font.impl){pn_text_source_t src=pn_font_reading_source();st=pn_font_open(&s->font,s->pool,&src,size);}
            else st=pn_font_size(&s->font,size);
            if(st!=PN_OK)return st;
            st=pn_w_text_ex(&s->font,&s->canvas,s->label,(int)fx,(int)fy,s->canvas.width-(int)fx,PN_ALIGN_LEFT,(uint8_t)p.fill,false);
            if(st!=PN_OK)return st;
        }
    }
    s->depth--;return PN_OK;
}
pn_status_t pn_epub_svg_page(pn_pool_t *pool,pn_epub_t *epub,const char *path,const uint8_t salt[16],pn_frame_t *frame,pn_image_rect_t rect,pn_image_info_t *info){
    if(!pool || !epub || !path || !salt || !info)return PN_INVALID;
    if(frame && (rect.width<=0 || rect.height<=0 || rect.width>4096 || rect.height>4096))return PN_LIMIT;
    svg_t *s=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *s);if(!s)return PN_NO_MEMORY;
    *s=(svg_t){.pool=pool};s->paint[0]=(paint_t){.fill=0,.stroke=-1,.width=1,.size=16};
    pn_status_t st=PN_OK;uint8_t *pixels=NULL;
    if(frame){
        size_t bytes=(size_t)((rect.width+1)/2)*rect.height;
        pixels=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,bytes);if(!pixels)st=PN_NO_MEMORY;
        else if(!pn_frame_bind(&s->canvas,pixels,bytes,rect.width,rect.height))st=PN_INVALID;
        else pn_frame_clear(&s->canvas,15);
    }
    pn_epub_chapter_input_t chapter={0};
    if(st==PN_OK)st=pn_epub_chapter_open(epub,path,&chapter);
    if(st==PN_OK){pn_xml_input_t in={&chapter,pn_epub_chapter_read};pn_xml_hooks_t hooks={svg_start,svg_end,svg_text};
        st=pn_xml_parse(pool,&in,&hooks,s,1024u*1024u,salt);}
    if(st==PN_OK && frame){
        for(int y=0;y<rect.height && st==PN_OK;y++){
            st=pn_cancel_checkpoint();if(st!=PN_OK)break;
            for(int x=0;x<rect.width;x++)pn_frame_pixel(frame,rect.x+x,rect.y+y,pn_frame_get(&s->canvas,x,y));
        }
    }
    if(st==PN_OK)*info=s->info;
    pn_epub_chapter_close(&chapter);pn_font_close(&s->font);pn_free(pixels);pn_free(s);return st;
}
