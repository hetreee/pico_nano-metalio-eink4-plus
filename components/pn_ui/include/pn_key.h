/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：屏幕下方触摸三键的命中与短按/长按识别，设备和PC共用。
 * English: hit testing and short/long-press recognition for the three touch keys below the display, shared by device and PC.
 * 冻结：三键是触摸面板显示区外的三个独立感应点，不是GPIO；中心取本机实测 100/200/300（±30），
 *       与板级 config.h 的 TOUCH_VK_HOME_X/PREV_X/NEXT_X/TOUCH_VK_TOL 一一对应，改动须同步。
 * Frozen: the keys are three discrete touch pads outside the display, not GPIOs; centers are this
 *         board's measured 100/200/300 (±30) and mirror config.h TOUCH_VK_HOME_X/PREV_X/NEXT_X and
 *         TOUCH_VK_TOL, so both must change together.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define PN_KEY_AREA_TOP 1300 ///< 感应区上沿，显示区最大1216 / Strip top; the display ends at 1216
// 本机实测：三键中心 100/200/300，间距 100，容差 ±30。上游参考固件是 pitch 160、中心 80/240/400，
// 按其等分 200 与 300 都会落进中键，真机三键就废了两个。按键是三个独立感应点，不是整条屏宽三等分。
// Measured on this board: centers 100/200/300, 100 apart, ±30 tolerance. The upstream reference
// firmware used pitch 160 with centers 80/240/400, whose equal split maps both 200 and 300 onto the
// middle key; the keys are three discrete pads, not equal thirds of the full display width.
#define PN_KEY_PITCH 100 ///< 相邻键中心间距 / Center-to-center spacing
#define PN_KEY_CENTER1 100 ///< 左键中心 X / Left key center X
#define PN_KEY_CENTER2 (PN_KEY_CENTER1 + PN_KEY_PITCH) ///< 中键中心 X / Middle key center X
#define PN_KEY_CENTER3 (PN_KEY_CENTER2 + PN_KEY_PITCH) ///< 右键中心 X / Right key center X
#define PN_KEY_TOL 30 ///< 命中容差，与盖板键实测抖动一致 / Hit tolerance, matches the measured jitter
#define PN_KEY_1 0 ///< 导航上/左角色（全局对调后由物理中键产生）/ Nav-prev role (produced by the middle pad)
#define PN_KEY_2 1 ///< 确认/菜单角色（全局对调后由物理左键产生）/ Confirm/menu role (produced by the left pad)
#define PN_KEY_3 2 ///< 导航下/右角色（物理右键）/ Nav-next role (produced by the right pad)
#define PN_KEY_LONG_MS 600 ///< 长按阈值 / Long-press threshold
typedef enum {PN_KEY_NONE=0,PN_KEY_SHORT,PN_KEY_LONG} pn_key_event_t; ///< 识别结果 / Recognized event
typedef struct {
    int key; ///< 当前按住的键，-1无 / Held key, -1 for none
    uint64_t since; ///< 按下时刻毫秒 / Press time in ms
    unsigned empty; ///< 连续空采样 / Consecutive empty samples
    bool down,fired,cancelled,foreign; ///< 按住/已发长按/取消/起点不在键区 / Held/long fired/cancelled/started outside the strip
} pn_key_t;
/// 坐标命中感应点并映射为产品角色键码（左→KEY2、中→KEY1、右→KEY3），键区外-1。
/// Hit-test a pad and map it to the product role code (left->KEY2, middle->KEY1, right->KEY3); -1 outside the strip.
int pn_key_hit(int x,int y);
/// 每次触摸采样调用一次：长按按住满600ms时发一次；未发长按的单点按下在两次空采样后发短按；*key 为角色键码。
/// Feed every touch sample: a long press fires once after 600 ms held; otherwise a single-contact press fires a short press after two empty samples; *key is the role code.
/// 起点在键区外、多点、读错或滑出该键都取消本次。/ Starting outside the strip, multitouch, read errors or sliding off the key cancel the press.
pn_key_event_t pn_key_feed(pn_key_t *keys,unsigned count,int x,int y,bool valid,uint64_t now_ms,int *key);
/// 取消当前按压直到完全释放。/ Cancel the current press until fully released.
void pn_key_cancel(pn_key_t *keys);
/// 管理页短按（按角色键码）：KEY1 返回、KEY2 首页、KEY3 确认；长按/未知键不提交。
/// Management short press (role codes): KEY1 Back, KEY2 Home, KEY3 Confirm; no action on long/unknown keys.
int pn_key_management_command(int key,pn_key_event_t event,int back,int confirm,int home);
typedef enum {PN_KEY_READING_NONE=0,PN_KEY_READING_HOME,PN_KEY_READING_LOCK} pn_key_reading_command_t; ///< 阅读正文菜单键（KEY2）意图 / Reading-body menu-key intent
/// 阅读正文菜单键（KEY2，全局对调后为物理左键）：短按首页，长按锁屏；只分类，不访问UI或硬件。
/// Reading-body menu key (KEY2, the physical left pad after the global swap): short Home, long locks; classification only, no UI or hardware access.
pn_key_reading_command_t pn_key_reading_middle(pn_key_event_t);
