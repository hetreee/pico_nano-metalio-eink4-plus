/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：触摸三键识别，按下-保持-释放一次周期最多发一个事件。
 * English: touch-key recognition; one press-hold-release cycle emits at most one event.
 * 冻结：只依赖坐标与时间，不做硬件访问。/ Frozen: coordinates and time only, no hardware access.
 */
#include "pn_key.h"
/// 名字沿用上游 middle；全局对调后它是阅读菜单键 KEY2（物理左键）。
/// The name is kept from upstream; after the global swap this is the reading menu key KEY2 (physical left).
pn_key_reading_command_t pn_key_reading_middle(pn_key_event_t event){return event==PN_KEY_SHORT?PN_KEY_READING_HOME:event==PN_KEY_LONG?PN_KEY_READING_LOCK:PN_KEY_READING_NONE;}
int pn_key_management_command(int key,pn_key_event_t event,int back,int confirm,int home){
    if(event!=PN_KEY_SHORT)return -1;
    return key==PN_KEY_1?back:key==PN_KEY_2?home:key==PN_KEY_3?confirm:-1;
}
#include <stddef.h>
/// 物理感应点→产品角色：全局对调 KEY1↔KEY2，右键不变。
/// Physical pads to product roles: global KEY1<->KEY2 swap; the right pad keeps KEY3.
/// 左=确认/菜单（KEY2）、中=导航上/左（KEY1）、右=导航下/右（KEY3）。
/// Left=confirm/menu (KEY2), middle=nav prev (KEY1), right=nav next (KEY3).
static const int key_roles[3]={PN_KEY_2,PN_KEY_1,PN_KEY_3};
/// 三个独立感应点：各键中心 ± 容差；命中后返回已全局对调的角色键码。
/// Three discrete pads: each center ± tolerance; a hit returns the globally swapped role code.
int pn_key_hit(int x,int y){
    if(y<PN_KEY_AREA_TOP || x<0)return -1;
    if(x>=PN_KEY_CENTER1-PN_KEY_TOL && x<=PN_KEY_CENTER1+PN_KEY_TOL)return key_roles[0];
    if(x>=PN_KEY_CENTER2-PN_KEY_TOL && x<=PN_KEY_CENTER2+PN_KEY_TOL)return key_roles[1];
    if(x>=PN_KEY_CENTER3-PN_KEY_TOL && x<=PN_KEY_CENTER3+PN_KEY_TOL)return key_roles[2];
    return -1;
}
void pn_key_cancel(pn_key_t *k){if(k && k->down)k->cancelled=true;}
pn_key_event_t pn_key_feed(pn_key_t *k,unsigned count,int x,int y,bool valid,uint64_t now,int *key){
    if(!k || !key)return PN_KEY_NONE;
    if(!valid || count>1){if(k->down)k->cancelled=true;k->empty=0;return PN_KEY_NONE;}
    if(!count){
        if(!k->down)return PN_KEY_NONE;
        if(++k->empty<2)return PN_KEY_NONE;
        bool submit=!k->cancelled && !k->fired && !k->foreign && k->key>=0;int pressed=k->key;
        *k=(pn_key_t){.key=-1};
        if(!submit)return PN_KEY_NONE;
        *key=pressed;return PN_KEY_SHORT;
    }
    k->empty=0;int hit=pn_key_hit(x,y);
    if(!k->down){*k=(pn_key_t){.key=hit,.since=now,.down=true,.foreign=hit<0};return PN_KEY_NONE;}
    if(k->foreign || k->cancelled || k->fired)return PN_KEY_NONE;
    if(hit!=k->key){k->cancelled=true;return PN_KEY_NONE;}
    if(now>=k->since && now-k->since>=PN_KEY_LONG_MS){k->fired=true;*key=k->key;return PN_KEY_LONG;}
    return PN_KEY_NONE;
}
