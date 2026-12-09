/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_widgets.h"
#include "pn_feedback.h"

#define PN_WB_TITLE "AI看板" ///< 娱乐入口名称 / Entertainment entry name
#define PN_WB_SLOTS 6 ///< 每页最多六个会话 / Maximum sessions per page
#define PN_WB_LINE 384 ///< 一页 UTF-8 快照含结束符的容量 / Snapshot page capacity including terminator
#define PN_WB_SCRATCH (768u * 64u / 2u) ///< 横排字带缓存 / Landscape text strip bytes
enum { PN_WB_EXIT=600, PN_WB_OVERVIEW, PN_WB_DEMO, PN_WB_NEXT, PN_WB_CARD };
typedef struct {
    char id[9]; ///< 主机生成的会话标识 / Host-generated session ID
    char project[37]; ///< UTF-8 项目简称 / Short UTF-8 project label
    unsigned char provider, state; ///< 客户端及工作阶段 / Client and activity
    unsigned char visible_state; ///< 稳定后用于显示的工作阶段 / Activity after visual debouncing
    uint64_t phase_since; ///< 最近一次原始阶段变化时间 / Time of last raw phase change
    uint64_t loop_started; ///< 当前可见状态的动画起点 / Animation origin for the current visible state
} pn_wb_slot_t;
typedef struct {
    pn_wb_slot_t slots[PN_WB_SLOTS]; ///< 最近完整快照 / Most recent complete snapshot
    unsigned count, selected; ///< 有效卡数与关注项 / Populated and focused card
    unsigned page, wanted_page, total; ///< 已显示页、请求页（从零开始）与总会话数 / Shown page, requested page (zero-based), and total sessions
    uint64_t turn_at; ///< 总览轮播的下次翻页时间，零表示暂停 / Next overview page deadline, zero while paused
    bool next_detail; ///< 跨页后关注第一个会话 / Focus the first session after a requested detail turn
    unsigned pose_mask; ///< 当前显示动作帧的卡片 / Cards currently showing the action frame
    bool detail, demo, online, unavailable, dirty, pose; ///< 视图与呈现状态 / View and presentation state
    uint64_t seen, retry; ///< 心跳与重绘时限 / Heartbeat and retry deadlines
} pn_workbench_t;
typedef struct {
    pn_feedback_box_t areas[16]; ///< 六个角色、状态、页码与连接图标的独立区域 / Independent pet, status, page and link regions
    unsigned count; ///< 局部区域数 / Number of local rectangles
    bool full; ///< 首帧或布局更换，按完整目标比较 / Compare the complete target on entry or a layout change
} pn_wb_damage_t;
typedef struct {
    char chosen[PN_WB_LINE]; ///< 当前批次的候选页 / Candidate page in the current batch
    unsigned total,next; ///< 批次会话数与预期页序 / Batch size and expected page index
    bool found_focus,skip_legacy; ///< 已找到关注会话及兼容帧标记 / Focus match and compatibility-frame marker
} pn_wb_stream_t;
/// 在有序快照末尾交付请求页，当前关注会话换页时优先跟随。/ At the end of an ordered snapshot return the requested page, following a focused session that moved.
const char *pn_wb_collect(pn_wb_stream_t *stream,const char *line,unsigned wanted_page,const char *focus_id);
/// 用通过边界校验的完整快照替换状态。/ Atomically accept a validated complete snapshot.
bool pn_wb_receive(pn_workbench_t *w,const char *line,uint64_t now);
/// 推进双帧循环与失联检测。/ Advance two-frame loops and detect link expiry.
void pn_wb_tick(pn_workbench_t *w,uint64_t now);
/// 处理卡片、总览及显式演示操作。/ Handle cards, overview and explicit demo actions.
void pn_wb_command(pn_workbench_t *w,int action,uint64_t now);
/// 对横向 AI看板的屏幕坐标进行命中。/ Hit-test landscape workbench coordinates.
int pn_wb_hit(const pn_workbench_t *w,int x,int y);
/// 横向界面绘入设备竖向缓冲；scratch由调用方提供。/ Render landscape into the physical portrait buffer using caller scratch.
pn_status_t pn_wb_render(const pn_workbench_t *w,pn_font_t *font,pn_frame_t *out,uint8_t *scratch);
/// 在已确认底图上只画可见差异；previous 为空时整绘。/ Paint visible changes on the confirmed base; NULL requests a full render.
pn_status_t pn_wb_render_update(const pn_workbench_t *w,const pn_workbench_t *previous,pn_font_t *font,pn_frame_t *out,uint8_t *scratch,pn_wb_damage_t *damage);
/// 娱乐格内的 AI看板图标。/ Workbench icon in the entertainment grid.
void pn_wb_icon(pn_frame_t *frame,int x,int y);
