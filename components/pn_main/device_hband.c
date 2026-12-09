/* SPDX-License-Identifier: Apache-2.0
 * 中文：edcbook「横条」翻页的应用层实现——逻辑行等分 N 条，每条单独下发一次局部刷新，只有该带的物理列加电压，
 * 其余所有行照常走时钟输出保持；条带之间让出 CPU，全部成功后一次回写 back_fb。
 * 耗时口径（实测基线）：驱动每相都要把全部 684 条物理行时钟走一遍（render.c 的 lines_total=epd_lcd_get_display_lines()，
 * render_lcd.c 对区域外的行只填 0 仍然逐行推送），而板级帧把逻辑行映射成物理列，一条逻辑横带因此横跨全部物理行，
 * 所以每条带的耗时 ≈ 37 相 × 13.5 ms ≈ 500 ms，与带高无关；总耗时 ≈ N × 每带耗时。想压到 1 s 以内只能减 N（N≈2）或截断相数。
 * English: application-layer edcbook "horizontal bands": the logical rows split into N bands and each band gets its own local
 * push where only that band's native columns take voltage while every other row clocks a hold; the CPU is yielded between
 * bands and back_fb is written back once after all of them succeeded.
 * Cost model (measured baseline): every phase clocks all 684 physical lines (render.c sets lines_total to
 * epd_lcd_get_display_lines() and render_lcd.c still pushes every line, filling zeros outside the area), and the board layout
 * maps logical rows to physical columns, so one logical bar spans all physical lines: a band costs about 37 phases x 13.5 ms
 * ~= 500 ms regardless of its height; the total is about N times that. Getting under one second needs a smaller N (~2) or
 * a truncated phase count. */
#include "device_hband.h"
#include "device_ripple.h"
#include <string.h>
#if defined(ESP_PLATFORM)
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "epdiy.h"
#define HBAND_TAG "pn_hband"
#define HBAND_LOG(...) ESP_LOGI(HBAND_TAG,__VA_ARGS__)
#else
#define HBAND_LOG(...) ((void)0)
#endif

#define HBAND_ROWS 1216       ///< 逻辑行数（竖屏高）/ Logical rows (portrait height)
#define HBAND_COLS 684        ///< 逻辑列数（竖屏宽）/ Logical columns (portrait width)
#define HBAND_NATIVE_W 1216   ///< 物理列数（面板宽）/ Native columns (panel width)
#define HBAND_NATIVE_H 684    ///< 物理行数（面板高）/ Native rows (panel height)
#define HBAND_ROW_BYTES 608   ///< 物理帧行字节数＝1216像素/2 / Physical frame row bytes = 1216 pixels / 2
#define HBAND_MAX_BANDS 32    ///< 单次切带上限（脏带位图大小）/ Upper bound on bands per sweep (dirty-band bitmap size)

static bool hband_enabled=PN_HBAND_ENABLE!=0;
void pn_device_hband_enable(bool on){hband_enabled=on;}
bool pn_device_hband_enabled(void){return hband_enabled;}

/// 一条带在物理帧上的列范围：板级帧布局是「物理行 = 683-逻辑x、物理列 = 逻辑y」（device_frame.c 的成对半字节转换），
/// 所以逻辑行 y0..y1 的横条正好落在物理列 [y0, y1) 上，仍横跨全部 684 条物理行。
/// Column range of one band in the physical frame: the board layout maps logical rows to physical columns and logical columns to
/// reversed physical rows (device_frame.c's paired-nibble conversion), so a bar of logical rows y0..y1 sits exactly on physical
/// columns [y0, y1) while still spanning all 684 physical rows.
static void hband_columns(int y0,int y1,int *first,int *last){*first=y0;*last=y1;}

/// 波形里该模式的相数（1 个温区、无逐相变时）。失败返回 0，只用于日志。
/// Phase count of that mode in the waveform (one temperature range, no per-phase timing). Returns 0 on failure; logs only.
static int hband_phases(const EpdWaveform *waveform,enum EpdDrawMode mode){
    const int type=(int)mode&0x3f;
    if(!waveform || !waveform->mode_data)return 0;
    for(int i=0;i<waveform->num_modes;i++){
        const EpdWaveformMode *entry=waveform->mode_data[i];
        if(!entry || entry->temp_ranges!=1 || !entry->range_data || !entry->range_data[0])continue;
        if((int)entry->type==type)return entry->range_data[0]->phases;
    }
    return 0;
}

enum EpdDrawError pn_device_hband_refresh(EpdiyHighlevelState *hl,const EpdWaveform *waveform,enum EpdDrawMode mode,int temperature,bool white_push,bool reverse,int bands,pn_device_hband_info_t *info){
    pn_device_hband_info_t summary;memset(&summary,0,sizeof summary);
    if(info)*info=summary;
#if !defined(ESP_PLATFORM)
    (void)hl;(void)waveform;(void)mode;(void)temperature;(void)white_push;(void)reverse;(void)bands;
    return EPD_DRAW_LOOKUP_NOT_IMPLEMENTED;
#else
    if(!hl || !waveform || !hl->front_fb || !hl->back_fb || !hl->difference_fb || !hl->dirty_lines || !hl->dirty_columns)return EPD_DRAW_INVALID_CROP;
    if(epd_width()!=HBAND_NATIVE_W || epd_height()!=HBAND_NATIVE_H)return EPD_DRAW_INVALID_CROP;
    if(bands<1)bands=1;else if(bands>HBAND_MAX_BANDS)bands=HBAND_MAX_BANDS;
    summary.bands=bands;summary.white_push=white_push;summary.phases=hband_phases(waveform,mode);

    // 1) 残影账本：先记下本次变过色的像素；白推再把「账上且保持纯白」的已显示参考临时改成纯黑，
    //    使差分成为 0→15（原GL16该项约18个纯白相、没有黑相），驱动结束后的整帧回写自然恢复为白。
    //    Ghost ledger first: record this turn's changed pixels, then the white push temporarily turns the shown reference of
    //    ledger pixels staying pure white black so the difference becomes 0->15 (about 18 pure-white phases, no dark phase);
    //    the whole-frame write-back at the end restores white by itself.
    summary.pushed=(uint32_t)pn_device_ripple_white_prepare(hl->front_fb,hl->back_fb,white_push);

    // 2) 差分整帧只算一次，各带共用；每条带只把自己那一段物理列留在列掩码里，带外像素一律不驱动。
    //    The difference is computed once for the whole frame and shared by every band; each band leaves only its own native
    //    column range in the column mask, so nothing outside the band is driven.
    const EpdRect full=epd_full_screen();
    (void)epd_difference_image_cropped(hl->front_fb,hl->back_fb,full,hl->difference_fb,hl->dirty_lines,hl->dirty_columns);

    // 3) 先记下哪些带有变化：没有变化的带不必扫一遍完整相序列，只占一行日志。reverse 时按末带→首带的顺序记。
    //    Record which bands have changes first: an unchanged band must not scan a complete phase run and only costs a log line.
    //    With reverse the steps walk from the last band back to the first.
    uint8_t dirty[HBAND_MAX_BANDS];
    for(int i=0;i<bands;i++){
        const int k=reverse?bands-1-i:i;
        const int y0=(int)((int64_t)HBAND_ROWS*k/bands),y1=(int)((int64_t)HBAND_ROWS*(k+1)/bands);
        int first,last;hband_columns(y0,y1,&first,&last);
        int from=first/2,to=(last+1)/2;if(to>HBAND_ROW_BYTES)to=HBAND_ROW_BYTES;
        uint8_t hit=0;
        for(int b=from;b<to;b++)if(hl->dirty_columns[b]){hit=1;break;}
        dirty[i]=hit;
    }

#if PN_HBAND_PHASE_LIMIT > 0
    const int saved_limit=epd_phase_limit_get();
    epd_set_phase_limit(PN_HBAND_PHASE_LIMIT);
#endif
    const EpdWaveform *saved_waveform=hl->waveform;hl->waveform=waveform;
    const int64_t started=esp_timer_get_time();
    const int column_bytes=(HBAND_NATIVE_W+1)/2;
    enum EpdDrawError err=EPD_DRAW_SUCCESS;
    for(int i=0;i<bands && err==EPD_DRAW_SUCCESS;i++){
        const int k=reverse?bands-1-i:i;
        const int y0=(int)((int64_t)HBAND_ROWS*k/bands),y1=(int)((int64_t)HBAND_ROWS*(k+1)/bands);
        int first,last;hband_columns(y0,y1,&first,&last);
        int from=first/2,to=(last+1)/2;if(to>HBAND_ROW_BYTES)to=HBAND_ROW_BYTES;
        const int64_t band_started=esp_timer_get_time();
        if(!dirty[i]){
            HBAND_LOG("RIPPLE_BAND %d/%d y=%d..%d rows=%d cols=%d..%d skip=1",i+1,bands,y0,y1-1,y1-y0,first,last-1);
            if(i+1<bands)vTaskDelay(1);
            continue;
        }
        // 4) 列掩码只留本带（字节粒度，边界最多多驱动相邻 1 像素，同色项已清零故不可见）；逻辑横带横跨全部物理行，故行全标脏。
        //    The column mask keeps the band's own bytes only (byte granularity can drive one adjacent pixel at a boundary, which
        //    is invisible because same-color entries are zeroed); a logical bar spans every physical row, so all rows are dirty.
        memset(hl->dirty_columns,0,(size_t)column_bytes);
        for(int b=from;b<to;b++)hl->dirty_columns[b]=0xFF;
        for(int y=0;y<HBAND_NATIVE_H;y++)hl->dirty_lines[y]=true;
        err=epd_draw_base(full,hl->difference_fb,full,(enum EpdDrawMode)((int)MODE_PACKING_1PPB_DIFFERENCE|(int)mode),temperature,hl->dirty_lines,hl->dirty_columns,hl->waveform);
        if(err==EPD_DRAW_SUCCESS){
            summary.scanned++;
            if(!summary.rows_first)summary.rows_first=y1-y0;
            summary.rows_last=y1-y0;
        }
        HBAND_LOG("RIPPLE_BAND %d/%d y=%d..%d rows=%d cols=%d..%d result=%u band_ms=%llu",i+1,bands,y0,y1-1,y1-y0,first,last-1,(unsigned)err,
            (unsigned long long)((uint64_t)(esp_timer_get_time()-band_started)/1000u));
        if(i+1<bands)vTaskDelay(1);   /* 让出CPU：两条带之间输入/UI线程可以跑 / yield the CPU so input and UI threads run between bands */
    }
    hl->waveform=saved_waveform;
    summary.skipped=epd_last_leading_skip();
    summary.elapsed_ms=(uint64_t)(esp_timer_get_time()-started)/1000u;
#if PN_HBAND_PHASE_LIMIT > 0
    epd_set_phase_limit(saved_limit);
#endif
    if(err==EPD_DRAW_SUCCESS){
        // 5) 全部条带成功：只用一次整帧回写（等价于驱动整屏成功后的 back_fb 更新）。
        //    Every band succeeded: one whole-frame write-back (the same update the driver performs after a full-screen success).
        memcpy(hl->back_fb,hl->front_fb,(size_t)HBAND_ROW_BYTES*HBAND_NATIVE_H);
    }else{
        // 失败的扫描状态未知：账本记为不完整，下一次清残影退回整页。/ A failed scan leaves unknown state: mark the ledger incomplete so the next clean covers the page.
        pn_device_ripple_ghost_forget();
    }
    if(info)*info=summary;
    HBAND_LOG("RIPPLE_BAND done %d bands=%d rows=%d..%d phases=%d skip_phases=%d scanned=%d push_px=%u total_ms=%llu result=%u",
        summary.bands,summary.bands,summary.rows_first,summary.rows_last,summary.phases,summary.skipped,summary.scanned,summary.pushed,
        (unsigned long long)summary.elapsed_ms,(unsigned)err);
    return err;
#endif
}

