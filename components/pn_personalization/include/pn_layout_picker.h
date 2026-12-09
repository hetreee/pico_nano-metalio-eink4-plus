/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_layout_profiles.h"
#include "pn_keyboard.h"

enum {PN_LPICK_OPEN=3000,PN_LPICK_BACK,PN_LPICK_SAVE,PN_LPICK_LOAD,PN_LPICK_RENAME,PN_LPICK_CLEAR,PN_LPICK_CONFIRM,PN_LPICK_SLOT=3020,PN_LPICK_KEY=3200};
typedef struct {
    char names[PN_LAYOUT_SLOTS][PN_LAYOUT_NAME]; ///< 已保存的名称 / Stored names
    char edit[PN_LAYOUT_NAME]; ///< 名称草稿 / Draft name
    pn_keyboard_t kb; ///< 拼音键盘 / Pinyin keyboard
    const char *notice; ///< 操作反馈 / Feedback
    unsigned slot; ///< 当前选中槽位 / Selected slot
    bool active,editing,renaming,ready; ///< 页面和存储状态 / Screen and storage state
} pn_layout_picker_t;
typedef pn_status_t (*pn_layout_capture_fn)(void *,pn_layout_profile_t *);
/// 处理方案选择与命名，installed 仅在成功切换目标后置真。/ Handle selection and naming; installed signals a committed scope switch.
pn_status_t pn_layout_picker_event(pn_layout_picker_t *,int,pn_pool_t *,pn_media_t *state,const char *root,pn_media_t *assets,const pn_book_id_t *book,pn_layout_capture_fn,void *,bool *installed);
/// 绘制共享方案列表或命名页。/ Draw the shared list or name editor.
pn_status_t pn_layout_picker_draw(const pn_layout_picker_t *,pn_font_t *,pn_frame_t *,bool book);
/// 将触点映射到可见控件。/ Map a touch to a visible control.
int pn_layout_picker_hit(const pn_layout_picker_t *,int x,int y);
