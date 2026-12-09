/* SPDX-License-Identifier: Apache-2.0
 * 中文：锁屏外设停车；不读清输入中断，不改PMU/标定或复用组件。/ English: park locked peripherals without clearing input IRQs, changing PMU/calibration or editing reused components. */
#include "device_sleep_peripherals.h"
#include "cst836u.h"
#include "read_pico_board.h"
#include "esp_log.h"
#include <stddef.h>

/* 本机 TCA 位（CloudZao Metalio E-INK4 Plus），不是上游 pico_nano 的 SY7636A 位：
 *   P0.0/1/2 = TPS65185 VCOM_CTRL/PWRUP/WAKEUP（入睡必须全低）
 *   P0.3/4/5 = MOTOR/PA_EN/CAM_SCR_EN（各自owner，sleep 不动）
 *   P0.6/7   = 未接 / TPS65185 PWR_GOOD（输入）
 *   P1.2/1.4 = TP_RST/BT_PA_PWR 共享轨（睡眠保持高）
 *   P1.3     = 关机脉冲（睡眠必须低），P1.7 = 电源键（保持输入才能唤醒）
 * Upstream constants (XOE/SY_EN/TP_RST=128/INPUTS=0x64) describe the pico board
 * and made the precondition reject every sleep on this port. */
enum {
    TPS_RAILS=(1u<<0)|(1u<<1)|(1u<<2), ///< P0.0 VCOM_CTRL + P0.1 PWRUP + P0.2 WAKEUP
    P1_TP_RST=1u<<2, ///< P1.2 触摸/4G 共享复位
    P1_BT_PA_PWR=1u<<4, ///< P1.4 4G+BT+功放共享电源
    P1_RAILS=P1_TP_RST|P1_BT_PA_PWR, ///< P1.2/P1.4 睡眠期间必须保持的共享轨
    INPUTS=0xC0u ///< P0.6/P0.7 输入，P0.0..P0.5 输出 / P0.6/P0.7 inputs, P0.0..P0.5 outputs
};
static const char *TAG="pn_periph";
static struct {
    bool snapshot,mode_dirty,port_dirty,touch_dirty; ///< 尚需恢复的步骤 / Steps still requiring restoration
    uint8_t output0,output1,config1; ///< 不读Input寄存器的硬件快照 / Hardware snapshot without reading Input registers
    cst836u_handle_t touch; ///< 暂停输入owner后借用 / Borrowed after pausing the input owner
} saved;

/// EPD_MODE 是 GPIO19，由 epd_poweroff/poweron 管理；P0.0 在本机是 TPS VCOM_CTRL，
/// 不能拿它当上游的 MODE 位写。保留调用点，不碰 TCA。
/// EPD_MODE is GPIO19 and owned by epd_poweroff/poweron; P0.0 is TPS VCOM_CTRL
/// here, never the upstream MODE bit. Keep the call site, touch no TCA bit.
static esp_err_t mode_set(bool high){
    (void)high;
    return ESP_OK;
}
static esp_err_t reg_matches(uint8_t reg,uint8_t expected){
    uint8_t value=0;esp_err_t error=fca9555_read_reg(read_pico_fca9555(),reg,&value);
    return error==ESP_OK && value!=expected?ESP_FAIL:error;
}
pn_status_t pn_device_sleep_peripherals_suspend(void *touch){
    if(saved.snapshot || saved.touch_dirty)return PN_BUSY;
    fca9555_handle_t ioe=read_pico_fca9555();uint8_t config0=0;
    if(!ioe || read_pico_rails_on())return PN_BUSY;
    esp_err_t error=fca9555_read_reg(ioe,FCA9555_REG_CFG0,&config0);
    if(error==ESP_OK)error=fca9555_read_reg(ioe,FCA9555_REG_OUT0,&saved.output0);
    if(error==ESP_OK)error=fca9555_read_reg(ioe,FCA9555_REG_OUT1,&saved.output1);
    if(error==ESP_OK)error=fca9555_read_reg(ioe,FCA9555_REG_CFG1,&saved.config1);
    // 轨必须已断（P0.0/1/2 全低、真实 PGOOD 低），共享轨 P1.2/P1.4 必须仍高；
    // 方向保持板级默认（P0.6/7 输入、P1.7 电源键输入），否则浅睡无法被按键唤醒。
    // Rails must be off (P0.0/1/2 low and real PGOOD low) while the shared P1.2/P1.4
    // stay high; keep the board direction map so the P1.7 power key can still wake us.
    if(error!=ESP_OK || config0!=INPUTS || (saved.output0&TPS_RAILS) || (saved.output1&P1_RAILS)!=P1_RAILS){
        ESP_LOGW(TAG,"Suspend precondition failed error=%d cfg0=%02x out0=%02x out1=%02x",(int)error,config0,saved.output0,(unsigned)saved.output1);return PN_IO;
    }
    saved.snapshot=true;saved.touch=touch;
    // 写失败也可能已到达从机；先标记恢复责任。/ A failed transfer may still reach the slave; mark restoration responsibility before writing.
    saved.mode_dirty=true;error=mode_set(false);
    // 只清 P1.3 关机脉冲，P1.2/P1.4 共享轨保持高；方向不改，P1.7 继续做输入唤醒。
    // Clear only the P1.3 shutdown pulse; keep P1.2/P1.4 high and leave
    // directions alone so P1.7 remains an input wake source.
    if(error==ESP_OK){saved.port_dirty=true;error=fca9555_set_output(ioe,1,(uint8_t)(saved.output1&P1_RAILS));}
    if(error==ESP_OK)error=fca9555_set_config(ioe,1,saved.config1);
    if(error==ESP_OK)error=reg_matches(FCA9555_REG_OUT1,(uint8_t)(saved.output1&P1_RAILS));
    if(error==ESP_OK)error=reg_matches(FCA9555_REG_CFG1,saved.config1);
    if(error==ESP_OK && saved.touch){saved.touch_dirty=true;error=cst836u_set_mode(saved.touch,CST836U_MODE_DEEPSLEEP);}
    ESP_LOGI(TAG,"Suspend error=%d touch=%u out1=%02x cfg1=%02x",(int)error,(unsigned)(saved.touch!=NULL),(unsigned)(saved.output1&P1_RAILS),(unsigned)saved.config1);
    return error==ESP_OK?PN_OK:PN_IO;
}
pn_status_t pn_device_sleep_peripherals_resume(void){
    fca9555_handle_t ioe=read_pico_fca9555();bool failed=false;
    if(saved.mode_dirty){
        if(mode_set(false)==ESP_OK)saved.mode_dirty=false;else failed=true;
    }
    if(saved.port_dirty){
        // 先恢复方向，使原输入先释放，再恢复原输出锁存；不碰Port0方向和极性。/ Release original inputs before restoring latches; leave Port0 directions and polarity untouched.
        esp_err_t error=fca9555_set_config(ioe,1,saved.config1);
        if(error==ESP_OK)error=fca9555_set_output(ioe,1,saved.output1);
        if(error==ESP_OK)error=reg_matches(FCA9555_REG_CFG1,saved.config1);
        if(error==ESP_OK)error=reg_matches(FCA9555_REG_OUT1,saved.output1);
        if(error==ESP_OK)saved.port_dirty=false;else failed=true;
    }
    if(saved.touch_dirty){
        // 深睡写返回失败也复位；NORMAL影子并不证明芯片已应答。/ Reset even after a failed sleep write; a NORMAL shadow does not prove the chip responds.
        cst836u_info_t info;esp_err_t error=cst836u_wake(saved.touch);
        if(error==ESP_OK)error=cst836u_get_info(saved.touch,&info);
        if(error==ESP_OK)saved.touch_dirty=false;else failed=true;
    }
    if(!saved.mode_dirty && !saved.port_dirty && !saved.touch_dirty)saved.snapshot=false;
    ESP_LOGI(TAG,"Resume pending_mode=%u pending_port=%u pending_touch=%u",(unsigned)saved.mode_dirty,(unsigned)saved.port_dirty,(unsigned)saved.touch_dirty);
    return failed?PN_IO:PN_OK;
}
