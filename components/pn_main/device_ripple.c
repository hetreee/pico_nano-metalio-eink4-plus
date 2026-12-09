/* SPDX-License-Identifier: Apache-2.0
 * 中文：每拍为8个弧形等级各构一张原GC16相位LUT，查表时按输入行指针确定物理行、按段选表；未起步/已完成的等级输出保持。
 * English: each tick builds one original GC16 phase LUT per arc level; lookup derives the physical row from the input pointer and picks a table per run, with not-yet-started or finished levels holding. */
#ifndef PN_RIPPLE_DIAG
/// 临时诊断：每轮水波纹打印各带实际源相范围与像素数（RIPDBG），用于上机核对每带完整驱动。
/// Temporary diagnostic: log each band's real source phase window and pixel count per turn (RIPDBG).
#define PN_RIPPLE_DIAG 1
#endif
#include "device_ripple.h"
#include <string.h>
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#include "sdkconfig.h"
#include "epdiy.h"
#if PN_RIPPLE_DIAG
#include "esp_log.h"
#endif
#else
#define IRAM_ATTR
#endif
#if defined(ESP_PLATFORM)
#define PN_EXT_BSS EXT_RAM_BSS_ATTR ///< 大静态表放PSRAM，片内留给无线与任务栈 / Large static tables live in PSRAM, leaving internal RAM for radio and task stacks
#else
#define PN_EXT_BSS
#endif

static struct {
    bool armed,selected,invalid,changed_only,flat,white_push;int mode;
    int direction; ///< 行段表方向（0下一页/1上一页），供诊断日志 / Row-run direction for diagnostics
    bool diag; ///< 本轮已打印 RIPDBG / This turn's RIPDBG lines were printed
    const EpdWaveformPhases *source;
    const pn_ripple_row_t *rows;
    uint32_t (*tables)[256];
    const uint8_t *difference;
    pn_ripple_build_fn build;
    pn_ripple_lookup_fn lookup;
} active;
/// 每带像素数，仅在行段表生成后统计一次，供 RIPDBG。/ Pixels per band, counted once after the row runs are built, for RIPDBG.
static uint32_t band_pixels[2][PN_RIPPLE_BANDS];
static bool band_pixels_ready[2];
static uint8_t carrier_luts[PN_DEVICE_RIPPLE_MAX_PHASES+(PN_RIPPLE_BANDS-1)*PN_DEVICE_RIPPLE_STEP][16][4] PN_EXT_BSS;
static EpdWaveformPhases carrier;
static const EpdWaveformPhases *carrier_ranges[1];
static EpdWaveformMode carrier_mode;
static const EpdWaveformMode *carrier_modes[1];
static EpdWaveform carrier_wave;
/// 残影账本：每像素1bit，按差分缓冲物理布局（行×列）。/ Ghost ledger: one bit per pixel in the difference buffer's physical layout (rows × columns).
static uint8_t ghost[PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS/8] PN_EXT_BSS;
static bool ghost_all=true; ///< 账本不完整：下一次清理驱动整页 / Ledger incomplete: the next clean drives the whole page

enum { GC16_TYPE=2, GL16_TYPE=5, PACKING_1PPB_DIFFERENCE=0x100 };

/// 1 KiB 差分 LUT 的两种目标布局：S3/Xtensa 每项一个 uint32；S31 每项 1 字节、另有 3 份
/// 预移位副本（p0 用 0x300、p1 用 0x200、p2 用 0x100、p3 用 0x000）。
/// 原来直接按 uint32 下标清零/拼包只在 S3 成立；在 S31 上会清错 4 字节组并删掉真实迁移。
/// Two 1 KiB difference-LUT layouts: S3/Xtensa stores one uint32 per entry; S31 stores one
/// byte per entry plus three pre-shifted copies (p0 at 0x300, p1 at 0x200, p2 at 0x100,
/// p3 at 0x000). Indexing as uint32 only holds on S3; on S31 it zeroes wrong four-byte
/// groups and removes real transitions.
#if defined(CONFIG_IDF_TARGET_ESP32S31)
/// 清零同色项在所有 4 份副本中的字节，未变像素才真正保持不动。
/// Zero the same-color entry in all four copies so unchanged pixels really hold.
static inline void ripple_zero_same(uint32_t *table,unsigned v){
    uint8_t *bytes=(uint8_t *)table;const unsigned index=(v<<4)|v;
    for(unsigned copy=0;copy<4;copy++)bytes[copy*256u+index]=0;
}
/// 取本像素（组内第 lane 个，lane=0 为低地址像素）的 2bit 动作，已放到输出字节的位段上。
/// 2-bit action for the lane-th pixel of the group (lane 0 is the low-address pixel), pre-shifted into the output byte.
static inline uint8_t ripple_table_action(const uint32_t *table,unsigned lane,uint8_t diff){
    return ((const uint8_t *)table)[(3u-lane)*256u+diff];
}
#else
static inline void ripple_zero_same(uint32_t *table,unsigned v){table[(v<<4)|v]=0;}
static inline uint8_t ripple_table_action(const uint32_t *table,unsigned lane,uint8_t diff){
    return (uint8_t)(table[diff]<<(2u*lane));
}
#endif

int pn_device_ripple_ticks(void){return carrier.phases;}
void pn_device_ripple_ghost_forget(void){ghost_all=true;}
void pn_device_ripple_ghost_clear(void){memset(ghost,0,sizeof ghost);ghost_all=false;}
bool pn_device_ripple_ghost_selective(void){return !ghost_all;}
void pn_device_ripple_ghost_note(const uint8_t *target,const uint8_t *shown){
    if(ghost_all || !target || !shown)return;
    // 4bpp帧每字节两像素且行宽恰为1216/2，故像素序号=2×字节偏移；每32位字8像素正好对应账本1字节。
    // 4bpp frames hold two pixels per byte with rows exactly 1216/2 bytes, so pixel index = 2 x byte offset; each 32-bit word's 8 pixels map to exactly one ledger byte.
    for(size_t k=0;k<sizeof ghost;k++){
        uint32_t a,b;memcpy(&a,target+4*k,4);memcpy(&b,shown+4*k,4);uint32_t x=a^b;if(!x)continue;
        x|=x>>1;x|=x>>2;x&=0x11111111u;uint8_t bits=0;for(unsigned i=0;i<8;i++)bits|=(uint8_t)(((x>>(4*i))&1u)<<i);ghost[k]|=bits;
    }
}
/// 四字节内各像素(to<<4|from)是否同色：同色字节结果为0。/ Same-color test for four (to<<4|from) bytes: a same-color byte yields zero.
static inline uint32_t changed_bytes(uint32_t w){return ((w>>4)^w)&0x0F0F0F0Fu;}
/// 差分就绪后、首拍前执行一次：柔和波纹把变化像素记入账本；选择性清理把账上同色像素改成from相差一级的迁移，
/// 使其仍按原GC16完整清理并落到同一目标灰度，而账外同色像素命中清零的同色项保持不动。
/// Run once after the difference is ready and before the first tick: gentle ripples record changed pixels; a selective clean rewrites ledger same-color pixels into a transition whose from differs by one level,
/// so they still run the complete original GC16 and land on the same target gray, while off-ledger same-color pixels hit the zeroed same-color entries and hold.
static void ghost_prepare(uint8_t *difference){
    if(ghost_all)return;
    uint32_t *words=(uint32_t *)difference;
    for(size_t i=0;i<(size_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS/4u;i++){
        uint32_t w=words[i],changed=changed_bytes(w);uint8_t *bits=&ghost[i/2u];unsigned shift=(unsigned)(i&1u)*4u;
        if(active.mode==GL16_TYPE){
            // 白推：账上且保持纯白(0xFF)的像素改为0→15迁移——原GL16该项只有约18个白相、没有黑相，推掉浅灰残影而不闪黑；推后出账。
            // White push: ledger pixels staying pure white (0xFF) become the 0->15 transition, whose original GL16 entry is about 18 white phases with no black phase, removing light-gray ghosts without a dark flash; pushed pixels leave the ledger.
            if(active.white_push){unsigned marks=(*bits>>shift)&15u;
                if(marks){for(unsigned j=0;j<4;j++)if((marks&(1u<<j)) && ((w>>(8*j))&0xFFu)==0xFFu){w&=~(0x0Fu<<(8*j));   /* P5_LEDGER: 白推后仍保留账本位 */}words[i]=w;}}
            if(!changed)continue;
            for(unsigned j=0;j<4;j++)if(changed&(0xFFu<<(8*j)))*bits|=(uint8_t)(1u<<(shift+j));
        }else{
            unsigned marks=(*bits>>shift)&15u;if(!marks)continue;
            for(unsigned j=0;j<4;j++)if((marks&(1u<<j)) && !(changed&(0xFFu<<(8*j))))w^=1u<<(8*j);
            words[i]=w;
        }
    }
}

/// 每拍为各等级构表；前导保持判断仍读载体中原样复制的前P相。/ Build one table per level per tick; leading-hold detection still reads the first P phases copied verbatim into the carrier.
static void ripple_build(uint8_t *lut,const EpdWaveformPhases *phases,int frame){
    (void)lut;(void)phases;
    for(int b=0;b<(active.flat?1:PN_RIPPLE_BANDS);b++){
        int phase=frame-b*PN_DEVICE_RIPPLE_STEP;
        if(phase>=0 && phase<active.source->phases)active.build((uint8_t *)active.tables[b],active.source,phase);
        else memset(active.tables[b],0,sizeof active.tables[b]);
        // 柔和波纹不驱动颜色未变的像素（差分索引to==from），只有变化的文字随波前替换。/ Gentle ripples never drive unchanged pixels (difference index to==from); only changed text follows the wavefront.
        if(active.changed_only)for(unsigned v=0;v<16;v++)ripple_zero_same(active.tables[b],v);
    }
#if defined(ESP_PLATFORM) && PN_RIPPLE_DIAG
    // 首拍记录各带实际源相窗口：带b在载体第f拍用源相 f-b，故起点 = max(0, 首拍-b)，终点恒为P-1
    // （末拍 ticks-1 的最晚带恰为 P-1）。若首拍>0（前导跳过）则前几带少了起相，可能留下上一页。
    // First tick logs each band's real source window: band b uses source phase f-b at carrier tick f,
    // so start = max(0, first tick - b) and end = P-1 (the last band hits P-1 exactly on the final tick).
    // A first tick above zero (leading skip) means the early bands start mid-sequence and can keep the old page.
    if(!active.diag && !active.flat && active.source){
        active.diag=true;
        for(int b=0;b<PN_RIPPLE_BANDS;b++){
            int from=frame-b*PN_DEVICE_RIPPLE_STEP;if(from<0)from=0;
            if(from>active.source->phases-1)from=active.source->phases-1;
            ESP_LOGI("RIPDBG","band=%d from=%d to=%d pixels=%u",b,from,active.source->phases-1,
                     (unsigned)band_pixels[active.direction][b]);
        }
    }
#endif
}
/// 四像素一组跨段时逐像素选表，组内像素顺序同原查表（低位在左）。/ A four-pixel group crossing runs selects per pixel, in the original order (low bits first).
static inline uint8_t IRAM_ATTR mixed_group(const pn_ripple_row_t *row,unsigned segment,const uint8_t *bytes,unsigned x){
    uint8_t packed=0;
    for(unsigned j=0;j<4;j++){while(row->end[segment]<=x+j)segment++;packed|=(uint8_t)(ripple_table_action(active.tables[row->band[segment]],j,bytes[x+j]));}
    return packed;
}
static void IRAM_ATTR ripple_lookup(const uint32_t *line,uint8_t *out,const uint8_t *lut,uint32_t width){
    (void)lut;
    uintptr_t at=(uintptr_t)line,base=(uintptr_t)active.difference;
    // 只接受冻结的完整差分布局；行号来自指针，禁止用调用次数推测。/ Accept only the frozen full difference layout; the row comes from the pointer, never a call count.
    if(width!=PN_RIPPLE_COLUMNS || at<base || at-base>=(uintptr_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS || (at-base)%PN_RIPPLE_COLUMNS){active.invalid=true;memset(out,0,width/4);return;}
    // 平铺（菜单维护）不错峰：整行一张表，交给原查表。/ Flat (menu maintenance) has no stagger: one table per line through the original lookup.
    if(active.flat){active.lookup(line,out,(const uint8_t *)active.tables[0],width);return;}
    const pn_ripple_row_t *row=&active.rows[(at-base)/PN_RIPPLE_COLUMNS];const uint8_t *bytes=(const uint8_t *)line;
    unsigned x=0,segment=0;
    while(x<PN_RIPPLE_COLUMNS){
        while(row->end[segment]<=x)segment++;
        unsigned stop=row->end[segment]&~3u;
        if(stop>x){
            const uint32_t *table=active.tables[row->band[segment]];unsigned n=stop-x;
            // 足够长的段交给原查表（含S3向量路径），短段逐组查同一张表。/ Long runs go to the original lookup (including the S3 vector path); short runs look up the same table group by group.
            if(n>=32)active.lookup((const uint32_t *)(bytes+x),out+x/4,(const uint8_t *)table,n);
            else for(unsigned g=x;g<stop;g+=4)out[g/4]=(uint8_t)(ripple_table_action(table,0,bytes[g])|ripple_table_action(table,1,bytes[g+1])|ripple_table_action(table,2,bytes[g+2])|ripple_table_action(table,3,bytes[g+3]));
            x=stop;continue;
        }
        out[x/4]=mixed_group(row,segment,bytes,x);x+=4;
    }
}
bool pn_device_ripple_begin(pn_device_ripple_memory_t *memory,const EpdWaveform *original,int mode,bool reverse,const uint8_t *difference,const EpdWaveform **waveform){
    return pn_device_ripple_begin_ex(memory,original,mode,reverse,false,false,difference,waveform);
}
bool pn_device_ripple_begin_ex(pn_device_ripple_memory_t *memory,const EpdWaveform *original,int mode,bool reverse,bool flat,bool white_push,const uint8_t *difference,const EpdWaveform **waveform){
    if((white_push && (mode!=GL16_TYPE || ghost_all)))return false;
    if(active.armed || !memory || !memory->tables || !original || !difference || !waveform || ((uintptr_t)difference&15u) || original->num_temp_ranges!=1 || !original->mode_data || (mode!=GC16_TYPE && mode!=GL16_TYPE))return false;
    const EpdWaveformPhases *source=NULL;
    for(int i=0;i<original->num_modes;i++)if(original->mode_data[i] && original->mode_data[i]->type==mode && original->mode_data[i]->temp_ranges==1)source=original->mode_data[i]->range_data[0];
    // 逐相变时会让同拍不同等级要求不同时长，拒绝。/ Per-phase timing would demand different durations for levels sharing a tick, so refuse.
    if(!source || !source->luts || source->phase_times || source->phases<1 || source->phases>PN_DEVICE_RIPPLE_MAX_PHASES)return false;
    int direction=reverse?1:0;
    if(!flat){
        if(!memory->rows[direction])return false;
        if(!memory->rows_ready[direction]){
            if(pn_ripple_rows(reverse,memory->rows[direction],PN_RIPPLE_ROWS)!=PN_OK)return false;
            memory->rows_ready[direction]=true;band_pixels_ready[direction]=false;
        }
        // 每带像素数只统计一次（行段表生成后不再变化），供 RIPDBG 核对每带覆盖。/ Count per-band pixels once after the runs are built, for RIPDBG coverage checks.
        if(!band_pixels_ready[direction]){
            memset(band_pixels[direction],0,sizeof band_pixels[direction]);
            for(int r=0;r<PN_RIPPLE_ROWS;r++){
                const pn_ripple_row_t *row=&memory->rows[direction][r];unsigned start=0;
                for(unsigned i=0;i<row->count;i++){
                    const unsigned end=row->end[i];
                    if(end>start)band_pixels[direction][row->band[i]]+=end-start;
                    start=end;
                }
            }
            band_pixels_ready[direction]=true;
        }
    }
    int ticks=source->phases+(flat?0:(PN_RIPPLE_BANDS-1)*PN_DEVICE_RIPPLE_STEP);
    memset(carrier_luts,0,sizeof carrier_luts);memcpy(carrier_luts,source->luts,(size_t)source->phases*16u*4u);
    carrier=(EpdWaveformPhases){.phases=ticks,.luts=&carrier_luts[0][0][0],.phase_times=NULL};
    carrier_ranges[0]=&carrier;carrier_mode=(EpdWaveformMode){.type=(uint8_t)mode,.temp_ranges=1,.range_data=carrier_ranges};carrier_modes[0]=&carrier_mode;
    // 前导跳过只看载体：柔和波纹的同色迁移不驱动，载体里也清零，免得因其早起步少跳。/ Leading skip reads only the carrier: gentle ripples zero same-color transitions there too so their early start never shortens the skip.
    /* GC16_FULL_LUT: 清残影用 GC16 时必须保留同色驱动相（0->0/15->15），否则白底残影永远清不掉 */
    bool changed_only=(mode==GL16_TYPE);
    if(changed_only)for(int f=0;f<source->phases;f++)for(int v=0;v<16;v++)carrier_luts[f][v][v/4]&=(uint8_t)~(3u<<(6-2*(v%4)));
    carrier_wave=(EpdWaveform){.num_modes=1,.num_temp_ranges=1,.mode_data=carrier_modes,.temp_intervals=original->temp_intervals};
    active.direction=direction;active.diag=false;
    active.flat=flat;active.white_push=white_push;
    active.source=source;active.rows=flat?NULL:memory->rows[direction];active.tables=memory->tables;active.difference=difference;
    active.selected=false;active.invalid=false;active.build=NULL;active.lookup=NULL;active.mode=mode;active.changed_only=changed_only;active.armed=true;
    // 载体是复用的静态对象：内容已随本轮波形重写，必须丢弃驱动按指针缓存的“最早动作相”。
    // 否则上一张表（如48相全表）的首相会让本轮的全局前导跳过过大，分带各自少跑起相。
    // The carrier is one reused static object: its content was just rewritten, so the driver's
    // pointer-keyed first-active cache must be dropped, or a previous table's first phases make
    // this turn's global leading skip too large and every band starts mid-sequence.
#if defined(ESP_PLATFORM)
    epd_leading_skip_discard();
#endif
    *waveform=&carrier_wave;return true;
}
bool pn_device_ripple_select(int mode,pn_ripple_build_fn *build,pn_ripple_lookup_fn *lookup){
    if(!active.armed || !build || !lookup || !*build || !*lookup || !(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode)return false;
    active.build=*build;active.lookup=*lookup;active.selected=true;
    ghost_prepare((uint8_t *)active.difference);
    *build=ripple_build;*lookup=ripple_lookup;return true;
}
bool pn_device_ripple_end(void){
    bool ok=active.armed && active.selected && !active.invalid;
    // 清残影成功清空账本；失败的扫描状态未知，下一次清整页。/ A successful clean empties the ledger; a failed scan leaves unknown state, so the next clean covers the page.
    if(ok && active.mode==GC16_TYPE)pn_device_ripple_ghost_clear();else if(!ok)ghost_all=true;
    active.flat=false;active.white_push=false;
    active.armed=false;active.selected=false;active.build=NULL;active.lookup=NULL;active.rows=NULL;active.difference=NULL;
    return ok;
}

/// 条带路径的账本前处理：先按目标帧与已显示参考记下本次变过色的像素（账本不完整时为空操作，下一次清残影退回整页）；
/// 需要白推时再把「账上且保持纯白」的已显示参考像素临时改成纯黑，使每条带的差分成为 0→15（原GL16该项约18个纯白相、没有黑相）。
/// 返回改写的像素数；条带路径全部成功后整帧回写，这些像素自然恢复为白。
/// Ledger preparation for the band path: record this turn's changed pixels first (a no-op while the ledger is incomplete, so the
/// next clean covers the page); with the white push enabled, temporarily turn the shown reference of ledger pixels staying pure
/// white black so every band's difference becomes 0->15 (about 18 pure-white phases, no dark phase). Returns the rewritten pixel
/// count; the band path's whole-frame write-back restores white.
size_t pn_device_ripple_white_prepare(const uint8_t *target,uint8_t *shown,bool white_push){
    if(!target || !shown)return 0;
    pn_device_ripple_ghost_note(target,shown);
    if(!white_push || ghost_all)return 0;
    // 4bpp帧一字节两像素、账本一字节八像素：目标与参考同位置半字节都为15才算「保持纯白」。
    // Two pixels per 4bpp byte and eight pixels per ledger byte; a nibble counts as staying pure white only when both read 15.
    size_t pushed=0;
    for(size_t k=0;k<sizeof ghost;k++){
        uint8_t marks=ghost[k];if(!marks)continue;
        const uint8_t *t=target+4u*k;uint8_t *s=shown+4u*k;
        for(unsigned j=0;j<8u;j++){
            if(!(marks&(uint8_t)(1u<<j)))continue;
            const unsigned shift=(j&1u)?4u:0u;
            const uint8_t mask=(uint8_t)(0x0Fu<<shift);
            if((t[j>>1]&mask)!=mask || (s[j>>1]&mask)!=mask)continue;
            s[j>>1]=(uint8_t)(s[j>>1]&(uint8_t)~mask);pushed++;
        }
    }
    return pushed;
}

#if defined(ESP_PLATFORM)
#include "output_common/lut.h"
_Static_assert((int)MODE_PACKING_1PPB_DIFFERENCE==(int)PACKING_1PPB_DIFFERENCE && (int)MODE_GC16==(int)GC16_TYPE && (int)MODE_GL16==(int)GL16_TYPE,"epdiy mode values");
/// 链接包装：仅render.c对外部选表函数的引用被替换，非水波纹任务原样返回。
/// Link wrapper: only render.c's external selector reference is replaced; non-ripple jobs return unchanged.
LutFunctionPair __real_find_lut_functions(enum EpdDrawMode mode,uint32_t size);
LutFunctionPair __wrap_find_lut_functions(enum EpdDrawMode mode,uint32_t size){
    LutFunctionPair pair=__real_find_lut_functions(mode,size);
    if(size<1024u)return pair;
    pn_ripple_build_fn build=pair.build_func;pn_ripple_lookup_fn lookup=pair.lookup_func;
    if(pn_device_ripple_select((int)mode,&build,&lookup)){pair.build_func=build;pair.lookup_func=lookup;}
    return pair;
}
#endif
