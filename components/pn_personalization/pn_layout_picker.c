/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_layout_picker.h"
#include "pn_widgets.h"
#include "pn_style_fonts.h"
#include "pn_paper.h"
#include <stdio.h>
#include <string.h>

enum {
    LIST_X = 32,
    LIST_Y = 196,
    SLOT_COLS = 2,
    SLOT_ROWS = (PN_LAYOUT_SLOTS + SLOT_COLS - 1) / SLOT_COLS,
    SLOT_W = 302,
    SLOT_H = 84,
    SLOT_COL_PITCH = 318, ///< 302 + 16px 列距 / 302 px cell + 16 px column gap
    SLOT_ROW_PITCH = 96,  ///< 84 + 12px 行距 / 84 px cell + 12 px row gap
    NOTICE_Y = 1028,
    FOOT = 1076,
    KB = 716,
    EDIT_BUTTON = 578
};
/// 槽位格同源几何坐标（绘制与命中复用）。/ Shared slot-cell rectangle for drawing and hit testing.
static void slot_rect(unsigned index,int *x,int *y){
    *x=LIST_X+(int)(index%SLOT_COLS)*SLOT_COL_PITCH;
    *y=LIST_Y+(int)(index/SLOT_COLS)*SLOT_ROW_PITCH;
}
static pn_status_t verify_assets(const pn_layout_profile_t *v,pn_pool_t *pool,pn_media_t *assets,pn_media_t *state,const char *root){
    const pn_style_t *s=&v->style;
    bool special=pn_style_font_selected(&s->chapter_font) || ((s->quote_flags&PN_STYLE_QUOTE_ENABLED) && pn_style_font_selected(&s->quote_font));
    if(!special && s->background!=PN_READING_BACKGROUND_EXTERNAL && v->fonts.primary.kind==PN_FONT_RESIDENT && v->fonts.fallback.kind==PN_FONT_RESIDENT)return PN_OK;
    if(!assets)return PN_STALE_MEDIA;
    pn_media_lease_t lease;pn_status_t st=pn_media_acquire(assets,PN_MEDIA_READ,&lease);if(st!=PN_OK)return st;
    st=pn_font_reference_verify_pooled(pool,&v->fonts.primary,assets,&lease);
    if(st==PN_OK)st=pn_font_reference_verify_pooled(pool,&v->fonts.fallback,assets,&lease);
    if(st==PN_OK && special){
        pn_media_lease_t guard;st=pn_media_acquire(state,PN_MEDIA_READ,&guard);
        if(st==PN_OK){
            pn_style_fonts_t faces={0};st=pn_style_fonts_prepare(&faces,s,pool,assets,&lease,state,&guard,root);
            if(st==PN_OK && ((pn_style_font_selected(&s->chapter_font) && !faces.assets[0].impl) ||
               ((s->quote_flags&PN_STYLE_QUOTE_ENABLED) && pn_style_font_selected(&s->quote_font) && !faces.assets[1].impl)))st=PN_STALE_JOB;
            pn_style_fonts_close(&faces);(void)pn_media_release(state,&guard);
        }
    }
    if(st==PN_OK && s->background==PN_READING_BACKGROUND_EXTERNAL){
        pn_paper_t paper={0};st=pn_paper_open(&paper,pool,assets,&lease,s);pn_paper_close(&paper);
    }
    (void)pn_media_release(assets,&lease);return st;
}
pn_status_t pn_layout_picker_event(pn_layout_picker_t *p,int cmd,pn_pool_t *pool,pn_media_t *state,const char *root,pn_media_t *assets,const pn_book_id_t *book,pn_layout_capture_fn capture,void *ctx,bool *installed){
    *installed=false;
    if(cmd==PN_LPICK_OPEN){
        *p=(pn_layout_picker_t){.active=true};
        for(unsigned i=0;i<PN_LAYOUT_SLOTS;i++){
            pn_status_t s=pn_layout_name(state,root,i,p->names[i]);
            if(s!=PN_OK && s!=PN_EMPTY){p->notice="无法读取方案，请返回后重试";return s;}
        }
        p->ready=true;return PN_OK;
    }
    if(!p->active)return PN_EMPTY;
    if(cmd==PN_LPICK_BACK){
        if(p->editing)p->editing=false;else p->active=false;
        p->notice=NULL;return PN_OK;
    }
    if(!p->ready)return PN_EMPTY;
    char *name=p->names[p->slot];p->notice=NULL;
    if(p->editing){
        if(cmd==PN_LPICK_CLEAR){p->edit[0]=0;pn_keyboard_apply(&p->kb,PN_KB_IME_CLEAR,p->edit,sizeof p->edit,sizeof p->edit-1);return PN_OK;}
        if(cmd>=PN_LPICK_KEY-64 && cmd<=PN_LPICK_KEY+126){
            (void)pn_keyboard_apply(&p->kb,cmd-PN_LPICK_KEY,p->edit,sizeof p->edit,sizeof p->edit-1);return PN_OK;
        }
        if(cmd!=PN_LPICK_CONFIRM)return PN_EMPTY;
        pn_keyboard_flush(&p->kb,p->edit,sizeof p->edit,sizeof p->edit-1);
        if(!*p->edit || strspn(p->edit," ")==strlen(p->edit)){p->notice="请输入方案名";return PN_OK;}
    }else{
        if(cmd>=PN_LPICK_SLOT && cmd<PN_LPICK_SLOT+PN_LAYOUT_SLOTS){p->slot=(unsigned)(cmd-PN_LPICK_SLOT);return PN_OK;}
        if(cmd==PN_LPICK_SAVE || (cmd==PN_LPICK_RENAME && *name)){
            p->editing=true;p->renaming=cmd==PN_LPICK_RENAME;
            if(*name)strcpy(p->edit,name);else snprintf(p->edit,sizeof p->edit,"排版%u",p->slot+1);
            pn_keyboard_reset(&p->kb);pn_keyboard_set_ime(&p->kb,true,true);return PN_OK;
        }
        if(cmd!=PN_LPICK_LOAD || !*name)return PN_EMPTY;
    }
    pn_status_t s;
    if(p->editing && p->renaming)s=pn_layout_rename(state,root,p->slot,p->edit);
    else{
        pn_layout_profile_t *v=pn_alloc_tagged(pool,PN_MEM_UI,sizeof *v);
        if(!v){p->notice="内存不足，请重试";return PN_NO_MEMORY;}
        *v=(pn_layout_profile_t){0};
        if(p->editing){
            s=capture(ctx,v);
            if(s==PN_OK)s=pn_layout_save(state,root,pool,p->slot,p->edit,v);
        }else{
            s=pn_layout_load(state,root,pool,p->slot,v);
            if(s==PN_OK){
                s=verify_assets(v,pool,assets,state,root);
                if(s!=PN_OK)p->notice="请检查方案使用的字体或背景文件";
            }
            if(s==PN_OK)s=pn_layout_install(state,root,pool,book,v);
        }
        pn_free(v);
    }
    if(s!=PN_OK){if(!p->notice)p->notice="操作失败，请检查存储后重试";return s;}
    if(p->editing){strcpy(name,p->edit);p->editing=false;p->notice="已保存";}
    else{p->active=false;*installed=true;}
    return PN_OK;
}
int pn_layout_picker_hit(const pn_layout_picker_t *p,int x,int y){
    if(pn_w_header_hit(x,y,false)==1)return PN_LPICK_BACK;
    if(!p->ready)return -1;
    if(p->editing){
        int k=pn_keyboard_hit(&p->kb,KB,x,y);if(k!=PN_KB_NONE)return PN_LPICK_KEY+k;
        if(y>=EDIT_BUTTON && y<EDIT_BUTTON+88 && x>=32 && x<652)return x<240?PN_LPICK_CLEAR:x>=256?PN_LPICK_CONFIRM:-1;
    }else if(x>=LIST_X && x<LIST_X+620){
        if(y>=LIST_Y && y<LIST_Y+SLOT_ROWS*SLOT_ROW_PITCH){
            unsigned col=(unsigned)(x-LIST_X)/SLOT_COL_PITCH;
            unsigned row=(unsigned)(y-LIST_Y)/SLOT_ROW_PITCH;
            int dx=(x-LIST_X)%SLOT_COL_PITCH,dy=(y-LIST_Y)%SLOT_ROW_PITCH;
            unsigned idx=row*SLOT_COLS+col;
            if(col<SLOT_COLS && idx<PN_LAYOUT_SLOTS && dx<SLOT_W && dy<SLOT_H)return PN_LPICK_SLOT+(int)idx;
        }
        if(y>=FOOT && y<FOOT+88){
            if(x<220)return p->names[p->slot][0]?PN_LPICK_RENAME:-1;
            if(x>=232 && x<430)return PN_LPICK_SAVE;
            if(x>=442 && p->names[p->slot][0])return PN_LPICK_LOAD;
        }
    }
    return -1;
}
pn_status_t pn_layout_picker_draw(const pn_layout_picker_t *p,pn_font_t *font,pn_frame_t *f,bool book){
    int old=font->pixels;pn_status_t s=pn_w_header(font,f,"< 返回",p->editing?"方案名称":"我的排版方案",NULL);
    if(s==PN_OK)s=pn_font_size(font,26);
    if(p->editing){
        pn_w_round_stroke(f,32,190,620,90,14,2,PN_UI_STROKE);
        if(s==PN_OK)s=pn_w_input_text(font,f,p->edit,52,248,580);
        if(s==PN_OK)s=pn_w_text(font,f,p->notice?p->notice:"可以输入中文或英文名称",40,332,600,PN_ALIGN_LEFT);
        if(s==PN_OK)s=pn_w_button(font,f,"清空",32,EDIT_BUTTON,208,88,0);
        const char *label=p->renaming?"保存名称":p->names[p->slot][0]?"覆盖此方案":"保存方案";
        if(s==PN_OK)s=pn_w_button(font,f,label,256,EDIT_BUTTON,396,88,PN_W_SELECTED);
        if(s==PN_OK)s=pn_keyboard_render(&p->kb,font,f,KB);
    }else{
        if(s==PN_OK)s=pn_w_group(font,f,book?"载入到本书":"载入为全局默认",172);
        if(s==PN_OK)s=pn_font_size(font,24);
        for(unsigned i=0;i<PN_LAYOUT_SLOTS && s==PN_OK;i++){
            int sx=0,sy=0;slot_rect(i,&sx,&sy);
            char empty[48];snprintf(empty,sizeof empty,"排版%u · 空",i+1);
            s=pn_w_button(font,f,*p->names[i]?p->names[i]:empty,sx,sy,SLOT_W,SLOT_H,p->slot==i?PN_W_SELECTED:0);
        }
        if(s==PN_OK)s=pn_font_size(font,24);
        if(s==PN_OK && p->notice)s=pn_w_text(font,f,p->notice,32,NOTICE_Y,620,PN_ALIGN_CENTER);
        bool used=*p->names[p->slot]!=0;
        if(s==PN_OK)s=pn_font_size(font,26);
        if(s==PN_OK)s=pn_w_button(font,f,"改名",32,FOOT,188,88,used?0:PN_W_DISABLED);
        if(s==PN_OK)s=pn_w_button(font,f,"保存当前",232,FOOT,198,88,p->ready?0:PN_W_DISABLED);
        if(s==PN_OK)s=pn_w_button(font,f,"载入",442,FOOT,210,88,used?PN_W_SELECTED:PN_W_DISABLED);
    }
    pn_status_t restore=pn_font_size(font,old);return s==PN_OK?restore:s;
}
