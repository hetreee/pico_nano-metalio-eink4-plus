/* SPDX-License-Identifier: Apache-2.0
 * 中文：区分FCA9555读取失败与真实拔卡，避免错误使BSP挂载状态永久失效。
 * English: distinguish FCA9555 read failure from removal, avoiding permanent BSP mount invalidation on errors. */
#include "device_card_presence.h"
#if defined(ESP_PLATFORM) || defined(PN_CARD_PRESENCE_STUB)
#include "read_pico_board.h"
pn_status_t pn_device_card_inputs(uint8_t *inputs){
    if(!inputs)return PN_INVALID;
    uint8_t raw=0xff;fca9555_handle_t ioe=read_pico_fca9555();
    if(!ioe || fca9555_read_reg(ioe,0,&raw)!=ESP_OK)return PN_IO;
    // 本机 TCA P0 与上游 pico_nano 的睡眠位不同：P0.7 是 TPS65185 PWR_GOOD，
    // P0.5 是 CAM/SCR_EN 输出（启动即高），P0.2 是 TPS WAKEUP 输出，P0.6 未接。
    // 上游 device_sleep.c 固定按 P0.2=CW_INT / P0.5=SY_PGOOD / P0.6=SD_CD 解码，
    // 因此在板级把真实 PGOOD 映射回 bit5；没有对应信号的位保持 0，避免把
    // “P5 输出高”误判成“轨仍在上电”（rails-pgood 无限重试的根因）。
    // The vendor board puts TPS65185 PWR_GOOD on P0.7; P0.5 is CAM/SCR_EN (always
    // high at boot), P0.2 is the TPS WAKEUP output and P0.6 is unwired. Translate
    // the real PGOOD into the upstream SY_PGOOD bit; leave absent signals at zero
    // so a high P5 output can never masquerade as “rails still on”.
    uint8_t mapped=0;
    if(raw&(1u<<7))mapped|=(1u<<5);
    *inputs=mapped;return PN_OK;
}
#else
#include "read_pico_sd.h"
pn_status_t pn_device_card_inputs(uint8_t *inputs){
    if(!inputs)return PN_INVALID;
    read_pico_sd_info_t info={0};esp_err_t error=read_pico_sd_get_info(&info);
    if(error==ESP_ERR_NOT_FOUND){*inputs=(1u<<2)|(1u<<6);return PN_OK;}
    if(error!=ESP_OK)return PN_IO;
    *inputs=(1u<<2)|(info.present && info.mounted?0:(1u<<6));return PN_OK;
}
#endif
pn_status_t pn_device_card_presence(void){
    uint8_t inputs;pn_status_t s=pn_device_card_inputs(&inputs);
    return s==PN_OK?((inputs&(1u<<6))?PN_STALE_MEDIA:PN_OK):s;
}
