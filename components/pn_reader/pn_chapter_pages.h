/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_alloc.h"
#include "pn_input_prefs.h"
#include "pn_semantic.h"
#include <string.h>

/// 精确向下取整 scale * part / total；普通书走一次乘除，极大输入避免乘法溢出。
/// Floor scale * part / total exactly, using a single multiply/divide when the product fits.
static inline uint64_t reading_fraction(uint64_t part,uint64_t total,uint64_t scale){
    if(!total || !part || !scale)return 0;
    if(part>=total)return scale;
    if(part<=UINT64_MAX/scale)return part*scale/total;
    uint64_t quotient=0,remainder=0;
    for(uint64_t bit=UINT64_C(1)<<63;bit;bit>>=1){
        quotient*=2;
        if(remainder>=total-remainder){remainder-=total-remainder;quotient++;}
        else remainder+=remainder;
        if(scale&bit){
            if(remainder>=total-part){remainder-=total-part;quotient++;}
            else remainder+=part;
        }
    }
    return quotient;
}
/// 只缓存当前版式及章节的页尾 / Retain page ends only for the active layout and chapter.
typedef struct {
    uint64_t begin,end,first,visible,visible_end,*ends; ///< 当前章范围、显示位置和派生页尾 / Active range, displayed anchor and derived page ends
    uint32_t generation,section; ///< 布局代次及资源序号 / Layout generation and spine index
    unsigned count,capacity; ///< 已缓存的页尾数及容量 / Stored page ends and allocated slots
    bool pending,refresh,paragraph; ///< 待补齐、待刷新及 TXT 段首 / Count pending, repaint pending and TXT paragraph start
    bool first_paragraph,visible_paragraph,after_visible_paragraph; ///< 当前实页的后继段首 / Paragraph state after the displayed page
    bool first_resolved; ///< EPUB 计数起点已解析 / EPUB counting origin resolved
    pn_xhtml_position_t first_position,at_visible,after_visible,next; ///< EPUB 下一页的语义位置 / Semantic cursor for the next EPUB page
} pn_chapter_pages_t;

static inline bool chapter_slot(pn_status_bar_prefs_t bar,unsigned slot){
    if(!bar.enabled || bar.position==PN_SBAR_POS_OFF)return false;
    for(unsigned i=0;i<PN_SBAR_SLOTS;i++){
        if(bar.slots[i]==slot || (bar.position==PN_SBAR_POS_DUAL && bar.bottom_slots[i]==slot))return true;
    }
    return false;
}
static inline uint64_t chapter_cursor(const pn_chapter_pages_t *c){
    return c->count?c->ends[c->count-1]:c->first;
}
static inline unsigned chapter_page_index(const pn_chapter_pages_t *c,uint64_t pos){
    unsigned lo=0,hi=c->count;
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(c->ends[mid]<=pos)lo=mid+1;else hi=mid;}
    return lo;
}
static inline bool chapter_pages_append(pn_chapter_pages_t *c,pn_pool_t *pool,uint64_t end){
    if(end<=chapter_cursor(c))return false;
    if(c->count==c->capacity){
        unsigned cap=c->capacity?c->capacity*2:32;
        if(cap<=c->capacity || cap>UINT32_MAX/sizeof(uint64_t))return false;
        uint64_t *ends=pn_alloc_optional(pool,PN_MEM_LAYOUT,cap*sizeof *ends);
        if(!ends)return false;
        if(c->count)memcpy(ends,c->ends,c->count*sizeof *ends);
        pn_free(c->ends);c->ends=ends;c->capacity=cap;
    }
    c->ends[c->count++]=end;
    return true;
}
/// 把实际显示区间接入页表。跨章页只归属起始章，下一章从顺翻实际到达的第一页起计。
/// Splice the displayed interval into the page chain. A straddling page belongs to its starting chapter.
static inline void chapter_pages_observe(pn_chapter_pages_t *c,uint32_t generation,uint32_t section,
        uint64_t begin,uint64_t end,uint64_t visible,uint64_t next,bool forward){
    bool arrived=forward && c->generation==generation && (c->section!=section || c->begin!=begin);
    if(c->generation!=generation || c->section!=section || c->begin!=begin || c->end!=end || visible<c->first){
        c->first=arrived?visible:begin;
        c->generation=generation;c->section=section;c->begin=begin;c->end=end;c->count=0;
        c->paragraph=true;c->first_paragraph=true;c->first_resolved=false;c->next=(pn_xhtml_position_t){0};
    }
    c->visible=visible;c->visible_end=next<end?next:end;
    unsigned i=chapter_page_index(c,visible);
    if(i<c->count && c->ends[i]!=c->visible_end){
        // 已显示页的前缀仍有效，失配的后缀需从真实断点接续。/ Keep the verified prefix and resume at the actual break.
        c->count=i;
        if(chapter_cursor(c)<visible)c->ends[c->count++]=visible;
    }
    c->pending=chapter_cursor(c)<end;
}
static inline bool chapter_append_visible(pn_chapter_pages_t *c,pn_pool_t *pool){
    if(!chapter_pages_append(c,pool,c->visible_end))return false;
    c->next=c->after_visible;c->paragraph=c->after_visible_paragraph;
    c->pending=chapter_cursor(c)<c->end;
    return true;
}
static inline unsigned chapter_page_at(const pn_chapter_pages_t *c,uint64_t pos){
    if(!c->count || chapter_cursor(c)<c->end)return 0;
    unsigned i=chapter_page_index(c,pos);
    return i<c->count && c->ends[i]==c->visible_end?i+1:0;
}
