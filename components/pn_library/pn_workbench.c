/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_workbench.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

enum { PN_PET_SIDE=56, PN_PET_STRIDE=70 };
enum { PN_PET_ACTION_MS=900, PN_PET_CYCLE_MS=3000, PN_WB_PAGE_MS=6000 };
extern const uint8_t pn_workbench_art_bytes[]; ///< 四角色、十状态与双帧的二值 PBM / Monochrome PBM of four pets, ten states, and two frames

static const char *const providers[]={"Codex","Antigravity","Grok Build","DeepSeek"};
static const char *const states[]={"待机","分析中","正在编辑","正在测试","等待确认","本轮结束","遇到错误","工作中","读取文件","状态待更新"};
static const char *const tips[]={"等待下一轮工作","正在分析任务","正在处理项目文件","等待测试结果","请回到电脑确认操作","请在电脑查看结果","请在电脑查看原因","正在执行工具","正在查看项目文件","等待客户端的新事件"};

// 普通工具阶段短暂抖动时保留当前动作。/ Hold the current pose through transient tool changes.
static bool routine(unsigned state){
    return state==1 || state==2 || state==7 || state==8;
}

static void animate(pn_workbench_t *w,uint64_t now,unsigned restart){
    unsigned active=0;
    for(unsigned i=0;(w->online || w->demo) && i<w->count;i++){
        pn_wb_slot_t *slot=&w->slots[i];
        if(restart&(1u<<i))slot->loop_started=now;
        // 按经过的时间取帧，慢刷或恢复时跳过积压帧。/ Sample elapsed time without queuing missed frames after slow draws or sleep.
        if((now-slot->loop_started)%PN_PET_CYCLE_MS<PN_PET_ACTION_MS)active|=1u<<i;
    }
    unsigned visible=w->detail?(1u<<w->selected):((1u<<w->count)-1);
    if((restart|(active^w->pose_mask))&visible)w->dirty=true;
    w->pose_mask=active;w->pose=active!=0;
}

static bool project_valid(const unsigned char *p,size_t len){
    if(!len || len>36)return false;
    for(size_t i=0;i<len;){
        unsigned c=p[i++];
        if(c<128){if(c<32 || c==127 || c=='|')return false;continue;}
        unsigned n=c<0xe0?1:c<0xf0?2:3;
        if(c<0xc2 || c>0xf4 || n>len-i)return false;
        if((c==0xe0 && p[i]<0xa0) || (c==0xed && p[i]>=0xa0) ||
           (c==0xf0 && p[i]<0x90) || (c==0xf4 && p[i]>=0x90))return false;
        while(n--)if((p[i++]&0xc0)!=0x80)return false;
    }
    return true;
}
static unsigned last_page(unsigned total){return total?(total-1)/PN_WB_SLOTS:0;}

static bool decimal(const char **p,unsigned *value){
    const char *s=*p;unsigned n=0;
    while(*s>='0' && *s<='9'){
        unsigned digit=(unsigned)(*s-'0');
        if(n>(UINT_MAX-digit)/10)return false;
        n=n*10+digit;s++;
    }
    if(s==*p || !n)return false;
    *value=n;*p=s;return true;
}

// PNW1 为单页；PNW2 的每一行独立携带一页及总数。/ PNW1 is a single page; each PNW2 line independently declares its page and total.
static const char *page_header(const char *line,unsigned *page,unsigned *total){
    *page=0;*total=0;
    if(!strncmp(line,"PNW1",4) && (!line[4] || line[4]=='\t'))return line+4;
    if(strncmp(line,"PNW2 ",5))return NULL;
    const char *p=line+5;
    if(!decimal(&p,page) || *p++!='/' || !decimal(&p,total) || *p!='\t')return NULL;
    (*page)--;
    return *page<=last_page(*total)?p:NULL;
}

const char *pn_wb_collect(pn_wb_stream_t *s,const char *line,unsigned wanted,const char *focus){
    if(!strcmp(line,"PNW2 legacy")){s->skip_legacy=true;return NULL;}
    bool skip=s->skip_legacy;s->skip_legacy=false;
    unsigned page,total;const char *items=page_header(line,&page,&total);
    if(!items){s->next=0;return NULL;}
    if(!total){s->next=0;return skip?NULL:line;}
    if(!page){s->total=total;s->next=0;s->found_focus=false;s->chosen[0]=0;}
    if(s->total!=total || page!=s->next){s->next=0;return NULL;}
    unsigned last=last_page(total);bool matched=false;
    for(const char *p=items;focus && *focus && (p=strchr(p,'\t'))!=NULL;){
        p++;
        if(p[0] && p[1]=='|' && !strncmp(p+2,focus,8) && p[10]=='|'){matched=true;break;}
    }
    if(matched || (!s->found_focus && page==(wanted>last?last:wanted))){
        size_t n=strlen(line);
        if(n>=sizeof s->chosen){s->next=0;return NULL;}
        memcpy(s->chosen,line,n+1);s->found_focus=matched;
    }
    s->next=page+1;
    if(page!=last)return NULL;
    s->next=0;
    return s->chosen[0]?s->chosen:NULL;
}

bool pn_wb_receive(pn_workbench_t *w,const char *line,uint64_t now){
    unsigned page,total;
    const char *p=page_header(line,&page,&total);
    if(!p)return false;
    pn_wb_slot_t slots[PN_WB_SLOTS]={0};
    unsigned count=0;
    while(*p){
        if(*p++!='\t' || count==PN_WB_SLOTS || strlen(p)<14)return false;
        pn_wb_slot_t *slot=&slots[count];
        if(p[0]<'0'||p[0]>'3'||p[1]!='|'||p[10]!='|'||p[11]<'0'||p[11]>'9'||p[12]!='|')return false;
        slot->provider=(unsigned char)(p[0]-'0');slot->state=(unsigned char)(p[11]-'0');
        if(strspn(p+2,"0123456789abcdef")!=8)return false;
        memcpy(slot->id,p+2,8);
        for(unsigned i=0;i<count;i++)if(!strcmp(slots[i].id,slot->id))return false;
        p+=13;
        size_t n=strcspn(p,"\t");
        if(!project_valid((const unsigned char *)p,n))return false;
        memcpy(slot->project,p,n);
        p+=n;count++;
    }
    if(total){
        unsigned remaining=total-page*PN_WB_SLOTS;
        if(count!=(remaining>PN_WB_SLOTS?PN_WB_SLOTS:remaining))return false;
    }else total=count;
    unsigned selected=0,mask=0;
    bool reset_timer=!w->online || w->total<=PN_WB_SLOTS || page!=w->page;
    bool visible=w->demo || !w->online || count!=w->count;
    for(unsigned i=0;i<count;i++){
        pn_wb_slot_t *next=&slots[i];const pn_wb_slot_t *prev=NULL;
        for(unsigned j=0;j<w->count;j++)if(!strcmp(next->id,w->slots[j].id)){prev=&w->slots[j];break;}
        next->phase_since=prev && prev->state==next->state?prev->phase_since:now;
        next->loop_started=prev && w->online?prev->loop_started:now;
        next->visible_state=next->state;
        if(prev && w->online && routine(prev->visible_state) && routine(next->state) && now-next->phase_since<3000)
            next->visible_state=prev->visible_state;
        if(!prev || prev->visible_state!=next->visible_state)mask|=1u<<i;
        if(next->provider!=w->slots[i].provider || strcmp(next->id,w->slots[i].id) || strcmp(next->project,w->slots[i].project))visible=true;
        if(!strcmp(w->slots[w->selected].id,next->id))selected=i;
    }
    bool keep_detail=w->detail && count && !strcmp(w->slots[w->selected].id,slots[selected].id);
    unsigned last=last_page(total);
    if(page!=(w->wanted_page>last?last:w->wanted_page) && (!keep_detail || w->next_detail))return false;
    if(w->next_detail){keep_detail=count!=0;selected=0;}
    if(w->detail!=keep_detail)reset_timer=true;
    if(w->total!=total || w->page!=page || w->detail!=keep_detail)visible=true;
    w->detail=keep_detail;w->next_detail=false;
    w->page=page;w->wanted_page=page;w->total=total;
    if(total<=PN_WB_SLOTS || w->detail)w->turn_at=0;
    else if(reset_timer || !w->turn_at)w->turn_at=now+PN_WB_PAGE_MS;
    w->selected=selected;w->count=count;
    memcpy(w->slots,slots,sizeof slots);
    if(visible)w->dirty=true;
    w->online=true;w->demo=false;w->seen=now;
    animate(w,now,mask);
    return true;
}
void pn_wb_tick(pn_workbench_t *w,uint64_t now){
    if(w->online && now-w->seen>=8000){
        w->online=false;w->dirty=true;w->turn_at=0;w->wanted_page=w->page;w->next_detail=false;
    }
    if(w->online && w->turn_at && now>=w->turn_at){
        w->wanted_page=w->page==last_page(w->total)?0:w->page+1;
        w->turn_at=0;
    }
    unsigned changed=0;
    for(unsigned i=0;w->online && i<w->count;i++){
        pn_wb_slot_t *slot=&w->slots[i];
        if(slot->visible_state!=slot->state && now-slot->phase_since>=3000){
            slot->visible_state=slot->state;changed|=1u<<i;
        }
    }
    animate(w,now,changed);
}
void pn_wb_command(pn_workbench_t *w,int action,uint64_t now){
    if(action==PN_WB_DEMO && !w->online && (!w->count || w->demo)){
        if(!w->demo){
            (void)pn_wb_receive(w,"PNW1\t0|00000001|2|PicoNano\t1|00000002|4|Studio\t2|00000003|3|Tools\t3|00000004|1|Notes",now);
            w->demo=true;w->online=false;
        }else{
            for(unsigned i=0;i<w->count;i++)w->slots[i].visible_state=w->slots[i].state=(w->slots[i].state+1)%10;
        }
        animate(w,now,(1u<<w->count)-1);
    }else if(action==PN_WB_OVERVIEW){
        w->detail=false;w->dirty=true;w->wanted_page=w->page;w->next_detail=false;
        w->turn_at=w->online && w->total>PN_WB_SLOTS?now+PN_WB_PAGE_MS:0;
    }
    else if(action==PN_WB_NEXT && w->count){
        if(w->detail && w->online && w->selected+1==w->count && w->total>PN_WB_SLOTS){
            w->wanted_page=w->page==last_page(w->total)?0:w->page+1;
            w->next_detail=true;return;
        }
        w->selected=w->detail?(w->selected+1)%w->count:0;
        w->detail=true;w->dirty=true;w->turn_at=0;w->wanted_page=w->page;w->next_detail=false;
    }else if(action>=PN_WB_CARD && (unsigned)(action-PN_WB_CARD)<w->count){
        w->selected=(unsigned)(action-PN_WB_CARD);w->detail=true;w->dirty=true;
        w->turn_at=0;w->wanted_page=w->page;w->next_detail=false;
    }
}
typedef struct {
    pn_feedback_box_t tile; ///< 横屏卡片边界 / Card bounds in landscape coordinates
    int pet_x,pet_y,scale; ///< 像素角色的原点、整数倍率 / Sprite origin and integer scale
    int text_x,text_w,name_y,status_y,project_y,tip_y; ///< 文字栏基准 / Text column anchors
} card_layout_t;

static card_layout_t card_layout(unsigned count,bool detail,unsigned index){
    if(detail || count==1)
        return (card_layout_t){{32,55,1152,532},96,118,7,572,564,135,218,309,392};
    int x=32+(int)(index%2)*588;
    if(count==2)
        return (card_layout_t){{x,55,564,532},x+141,70,5,x+94,432,363,419,492,0};
    // 五张只压缩下排；第六张出现时上排才缩小。/ With five pets only the lower row shrinks; the sixth also compacts the upper row.
    if(count==6 || (count==5 && index>=2)){
        unsigned column=count==5?index-2:index%3;
        int left=32+392*(int)column,top=count==5 || index>=3?332:56;
        return (card_layout_t){{left,top,368,258},left+1,top+42,3,left+177,187,top+45,top+104,top+166,0};
    }
    int y=56+(int)(index/2)*276;
    return (card_layout_t){{x,y,564,258},x+3,y+17,4,x+247,306,y+40,y+100,y+172,0};
}

int pn_wb_hit(const pn_workbench_t *w,int x,int y){
    if(x<0 || y<0 || x>=1216 || y>=684)return -1;
    if(y>=602){
        if(x>=450 && x<780 && w->detail)return PN_WB_OVERVIEW;
        if(x>=900 && !w->online && (!w->count || w->demo))return PN_WB_DEMO;
        if(x>=900 && w->detail && w->total>1)return PN_WB_NEXT;
    }
    if(!w->detail)for(unsigned i=0;i<w->count;i++){
        pn_feedback_box_t b=card_layout(w->count,false,i).tile;
        if(x>=b.x && x<b.x+b.width && y>=b.y && y<b.y+b.height)return PN_WB_CARD+(int)i;
    }
    return -1;
}

// 设备顺时针横放，全部主机/设备图元共用坐标映射。/ Rotate the device clockwise; host and device share the same drawing transform.
static void box(pn_frame_t *out,int x,int y,int w,int h,uint8_t gray){
    pn_frame_rect(out,y,1216-x-w,h,w,gray);
}
typedef struct {pn_font_t *font;pn_frame_t *out;uint8_t *scratch;pn_status_t status;} paint_t;
static void label(paint_t *p,const char *text,int x,int y,int width,int size){
    if(p->status!=PN_OK)return;
    pn_frame_t strip;
    if(!pn_frame_bind(&strip,p->scratch,PN_WB_SCRATCH,width,size+12)){p->status=PN_NO_MEMORY;return;}
    pn_frame_clear(&strip,15);
    p->status=pn_font_size(p->font,size);
    if(p->status==PN_OK)p->status=pn_w_text(p->font,&strip,text,0,size+1,width,PN_ALIGN_LEFT);
    for(int sy=0;sy<strip.height;sy++)for(int sx=0;sx<width;sx++){
        uint8_t shade=pn_frame_get(&strip,sx,sy);
        if(shade!=15)pn_frame_pixel(p->out,y+sy,1215-x-sx,shade);
    }
}
void pn_wb_icon(pn_frame_t *f,int x,int y){
    pn_frame_rect(f,x+13,y+24,102,73,0);pn_frame_rect(f,x+19,y+30,90,61,15);
    pn_frame_rect(f,x+41,y+47,8,14,0);pn_frame_rect(f,x+77,y+47,8,14,0);
    pn_frame_rect(f,x+55,y+69,16,5,5);pn_frame_rect(f,x+57,y+97,14,9,0);
    pn_frame_rect(f,x+35,y+106,58,6,0);
}
static const uint8_t *pet_frame(const pn_wb_slot_t *slot,bool pose){
    return pn_workbench_art_bytes+sizeof("P4\n560 448\n")-1
        +(slot->provider*2+(pose?0:1))*PN_PET_SIDE*PN_PET_STRIDE+slot->visible_state*(PN_PET_SIDE/8);
}
// 每行按位取黑点并合并连续像素，始终使用整数倍率。/ Draw runs of black pixels at integer scale from the packed atlas.
static void pet(pn_frame_t *out,int x,int y,int k,const pn_wb_slot_t *slot,bool pose){
    const uint8_t *bits=pet_frame(slot,pose);
    for(int row=0;row<PN_PET_SIDE;row++){
        int start=-1;
        for(int col=0;col<=PN_PET_SIDE;col++){
            bool ink=col<PN_PET_SIDE && (bits[row*PN_PET_STRIDE+col/8]&(0x80u>>(col%8)));
            if(ink && start<0)start=col;
            if(!ink && start>=0){box(out,x+start*k,y+row*k,(col-start)*k,k,0);start=-1;}
        }
    }
}
static bool posed(const pn_workbench_t *w,unsigned slot){
    return w->pose && (w->pose_mask&(1u<<slot)) && (w->online || w->demo);
}

static void note(pn_wb_damage_t *d,int x,int y,int width,int height){
    if(!d->full && d->count<sizeof d->areas/sizeof d->areas[0])
        d->areas[d->count++]=(pn_feedback_box_t){y,1216-x-width,height,width};
}

// 对同一状态只更新翻转的像素块，并提交其包围矩形。/ Repaint only flipped bits in a pose pair and submit their bounding box.
static void draw_pose_change(pn_frame_t *out,pn_wb_damage_t *damage,card_layout_t l,const pn_wb_slot_t *slot,bool pose){
    const uint8_t *target=pet_frame(slot,pose),*source=pet_frame(slot,!pose);
    int left=PN_PET_SIDE,top=PN_PET_SIDE,right=-1,bottom=-1;
    for(int y=0;y<PN_PET_SIDE;y++){
        const uint8_t *next=target+y*PN_PET_STRIDE,*prev=source+y*PN_PET_STRIDE;
        for(int byte=0;byte<PN_PET_SIDE/8;byte++){
            unsigned diff=next[byte]^prev[byte];
            if(!diff)continue;
            if(y<top)top=y;
            bottom=y;
            for(int bit=0;bit<8;bit++){
                unsigned mask=0x80u>>bit;
                if(!(diff&mask))continue;
                int x=byte*8+bit;
                if(x<left)left=x;
                if(x>right)right=x;
                box(out,l.pet_x+x*l.scale,l.pet_y+y*l.scale,l.scale,l.scale,next[byte]&mask?0:15);
            }
        }
    }
    if(right>=left)note(damage,l.pet_x+left*l.scale,l.pet_y+top*l.scale,(right-left+1)*l.scale,(bottom-top+1)*l.scale);
}

static void plug(pn_frame_t *f,bool online){
    int x=1136,y=16;
    box(f,x,y,60,38,15);
    int gap=online?0:12;
    box(f,x+1,y+17,10,4,0);
    box(f,x+10,y+9,13,20,0);
    box(f,x+19,y+12,9,4,0);box(f,x+19,y+22,9,4,0);
    box(f,x+25+gap,y+7,13,24,0);box(f,x+38+gap,y+17,8,4,0);
    if(!online){
        box(f,x+28,y+1,3,5,0);box(f,x+32,y+32,3,5,0);
    }
}

static bool same_card(const pn_wb_slot_t *a,const pn_wb_slot_t *b){
    return a->provider==b->provider && !strcmp(a->id,b->id) && !strcmp(a->project,b->project);
}

static void folder(pn_frame_t *out,int x,int y){
    box(out,x,y+5,22,15,0);box(out,x+2,y+7,18,11,15);
    box(out,x,y+2,9,4,0);box(out,x+8,y+4,4,3,0);
}

static void draw_card(paint_t *p,pn_wb_damage_t *damage,const pn_workbench_t *w,
                      const pn_workbench_t *old,unsigned i){
    card_layout_t l=card_layout(w->count,w->detail,i);
    unsigned prior=old && w->detail?old->selected:i;
    bool before=old && prior<old->count;
    bool exists=i<w->count;
    if(!before && !exists)return;
    const pn_wb_slot_t *slot=&w->slots[i],*previous=before?&old->slots[prior]:NULL;
    bool replace=!exists || !previous || !same_card(slot,previous);
    bool stage_changed=replace || slot->visible_state!=previous->visible_state;
    bool pose=posed(w,i);
    bool fresh=w->online || w->demo;
    bool draw_tip=l.tip_y && (stage_changed || fresh!=(old->online || old->demo));
    if(replace){
        pn_feedback_box_t b=l.tile;
        box(p->out,b.x,b.y,b.width,b.height,15);note(damage,b.x,b.y,b.width,b.height);
        if(!exists)return;
        box(p->out,b.x,b.y,b.width,1,7);
        label(p,providers[slot->provider],l.text_x,l.name_y,l.text_w,l.scale==3?25:32);
        folder(p->out,l.text_x,l.project_y+7);
        label(p,slot->project,l.text_x+33,l.project_y,l.text_w-33,l.scale==3?21:24);
    }
    if(stage_changed){
        int side=PN_PET_SIDE*l.scale;
        if(!replace){box(p->out,l.pet_x,l.pet_y,side,side,15);note(damage,l.pet_x,l.pet_y,side,side);}
        pet(p->out,l.pet_x,l.pet_y,l.scale,slot,pose);
    }else if(pose!=posed(old,prior))draw_pose_change(p->out,damage,l,slot,pose);
    if(stage_changed){
        int size=l.tip_y?50:l.scale==3?32:42;
        if(!replace){box(p->out,l.text_x,l.status_y,l.text_w,size+12,15);note(damage,l.text_x,l.status_y,l.text_w,size+12);}
        label(p,states[slot->visible_state],l.text_x,l.status_y,l.text_w,size);
    }
    if(draw_tip){
        if(!replace){box(p->out,l.text_x,l.tip_y,l.text_w,44,15);note(damage,l.text_x,l.tip_y,l.text_w,44);}
        label(p,fresh?tips[slot->visible_state]:"上次收到的状态",l.text_x,l.tip_y,l.text_w,28);
    }
}

static unsigned footer(const pn_workbench_t *w){
    if(w->demo)return 1;
    if(!w->online && !w->count)return 2;
    return w->detail && w->total>1?3:0;
}

pn_status_t pn_wb_render_update(const pn_workbench_t *w,const pn_workbench_t *old,
                                pn_font_t *font,pn_frame_t *out,uint8_t *scratch,pn_wb_damage_t *damage){
    paint_t p={font,out,scratch,PN_OK};
    *damage=(pn_wb_damage_t){0};
    bool same_grid=old && old->count>=3 && old->count<=4 && w->count>=3 && w->count<=4;
    if(!old || old->detail!=w->detail ||
       (!w->detail && (w->page!=old->page || (old->count!=w->count && !same_grid)))){
        old=NULL;damage->full=true;
        pn_frame_clear(out,15);
    }
    if(!old || w->online!=old->online){
        plug(out,w->online);
        note(damage,1136,16,60,38);
    }
    if(!w->count){
        if(!old || w->online!=old->online || w->unavailable!=old->unavailable){
            if(!old){pn_wb_slot_t idle={0};pet(out,99,143,6,&idle,false);}
            box(out,500,185,680,220,15);
            label(&p,w->online?"等待工作事件":"连接电脑",500,197,640,48);
            label(&p,w->online?"请在电脑上开始一个会话":w->unavailable?"串口未就绪，请重新进入":"使用 USB 数据线连接电脑",500,281,680,30);
            if(!w->online)label(&p,"打开电脑端 PicoNano AI看板",500,345,680,28);
            note(damage,500,185,680,220);
        }
    }else if(w->detail)draw_card(&p,damage,w,old,w->selected);
    else for(unsigned i=0;i<PN_WB_SLOTS;i++)draw_card(&p,damage,w,old,i);
    if(!old || footer(w)!=footer(old)){
        box(out,895,602,292,62,15);
        unsigned action=footer(w);
        if(action)label(&p,action==1?"切换演示":action==2?"查看演示":"下一会话",925,607,265,32);
        note(damage,895,602,292,62);
    }
    if(!old && w->detail)label(&p,"全部会话",480,607,270,32);
    if(!w->detail && (w->total>PN_WB_SLOTS || (old && old->total>PN_WB_SLOTS)) &&
       (!old || old->total!=w->total || old->page!=w->page)){
        box(out,32,606,400,54,15);
        if(w->total>PN_WB_SLOTS){
            char pages[64];
            snprintf(pages,sizeof pages,"%u / %u",w->page+1,last_page(w->total)+1);
            label(&p,pages,36,611,382,26);
        }
        note(damage,32,606,400,54);
    }
    return p.status;
}

pn_status_t pn_wb_render(const pn_workbench_t *w,pn_font_t *font,pn_frame_t *out,uint8_t *scratch){
    pn_wb_damage_t damage;
    return pn_wb_render_update(w,NULL,font,out,scratch,&damage);
}
