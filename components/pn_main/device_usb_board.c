/* SPDX-License-Identifier: Apache-2.0
 * 中文：S31 USB MSC：显式 UTMI PHY + 板级模拟开关(GPIO36) 把共享 USB 口切给 OTG；
 *       退出时释放 OTG PHY 并恢复 USB-Serial-JTAG。独占 SDMMC，退出先封回调再排空。
 * English: S31 USB MSC: explicit UTMI PHY plus the board analog switch (GPIO36) routing
 *          the shared USB connector to OTG; release the OTG PHY and restore USB-Serial-JTAG
 *          on exit. Exclusive SDMMC, fencing/draining callbacks before teardown. */
#include "device_usb.h"
#if defined(ESP_PLATFORM) || defined(PN_USB_BOARD_STUB)
#ifdef PN_USB_BOARD_STUB
#include "usb_board_stubs.h"
#else
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"
#include "esp_log.h"
#include "read_pico_sd.h"
#include "device_card_presence.h"
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#include "esp_private/usb_phy.h"
#include "esp_vfs_fat.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_msc.h"
#include "tusb.h"
#include "esp_mac.h"
#if CONFIG_IDF_TARGET_ESP32S31
#include "driver/gpio.h"
#include "hal/usb_serial_jtag_ll.h"
#endif
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static struct {
    sdmmc_card_t *card;
    usb_phy_handle_t otg;
    tinyusb_msc_storage_handle_t storage;
    bool host,msc,usb,remount_started,usj_released,mux_otg;
    uint64_t disconnected_at;
} board;
#ifndef PN_USB_BOARD_STUB
static char serial_number[13];
static const char *usb_strings[]={"\x09\x04","PicoNano","PicoNano TF Card",serial_number,"PicoNano TF Card"};
static const char *TAG="usb_board";
#if CONFIG_IDF_TARGET_ESP32S31
// 1.4 板：USB-C 的 D+/D- 经模拟开关分给 USB-Serial-JTAG(高) 或 OTG(低)。
// Board rev 1.4: the USB-C D+/D- go through an analog switch to USB-Serial-JTAG (high) or OTG (low).
#define PN_USB_ANA_SW_GPIO GPIO_NUM_36
#endif
#endif
static portMUX_TYPE gate_lock=portMUX_INITIALIZER_UNLOCKED;
static bool accepting;
static unsigned callbacks;
static bool enter_callback(void){bool yes;portENTER_CRITICAL(&gate_lock);yes=accepting;if(yes)callbacks++;portEXIT_CRITICAL(&gate_lock);return yes;}
static void leave_callback(void){portENTER_CRITICAL(&gate_lock);callbacks--;portEXIT_CRITICAL(&gate_lock);}
static bool fence_callbacks(void){portENTER_CRITICAL(&gate_lock);accepting=false;bool idle=callbacks==0;portEXIT_CRITICAL(&gate_lock);return idle;}
// 链接包装保留库的块读写实现；在停止时拒绝新回调，保护仍被读/写/容量查询借用的存储。
// Link wrappers retain library block I/O, rejecting new callbacks during stop and protecting storage borrowed by reads/writes/capacity queries.
extern int32_t __real_tud_msc_read10_cb(uint8_t,uint32_t,uint32_t,void *,uint32_t);
extern int32_t __real_tud_msc_write10_cb(uint8_t,uint32_t,uint32_t,uint8_t *,uint32_t);
extern bool __real_tud_msc_test_unit_ready_cb(uint8_t);
extern void __real_tud_msc_capacity_cb(uint8_t,uint32_t *,uint16_t *);
extern bool pn_usb_library_start_stop_cb(uint8_t,uint8_t,bool,bool);
int32_t __wrap_tud_msc_read10_cb(uint8_t l,uint32_t b,uint32_t o,void *p,uint32_t n){if(!enter_callback())return -1;int32_t r=__real_tud_msc_read10_cb(l,b,o,p,n);leave_callback();return r;}
int32_t __wrap_tud_msc_write10_cb(uint8_t l,uint32_t b,uint32_t o,uint8_t *p,uint32_t n){if(!enter_callback())return -1;int32_t r=__real_tud_msc_write10_cb(l,b,o,p,n);leave_callback();return r;}
bool __wrap_tud_msc_test_unit_ready_cb(uint8_t l){if(!enter_callback())return false;bool r=__real_tud_msc_test_unit_ready_cb(l);leave_callback();return r;}
void __wrap_tud_msc_capacity_cb(uint8_t l,uint32_t *b,uint16_t *n){if(!enter_callback()){*b=0;*n=512;return;}__real_tud_msc_capacity_cb(l,b,n);leave_callback();}
bool tud_msc_start_stop_cb(uint8_t l,uint8_t p,bool s,bool e){if(!enter_callback())return false;bool r=pn_usb_library_start_stop_cb(l,p,s,e);leave_callback();return r;}
void tud_msc_inquiry_cb(uint8_t l,uint8_t v[8],uint8_t p[16],uint8_t r[4]){(void)l;memset(v,' ',8);memset(p,' ',16);memset(r,' ',4);memcpy(v,"PicoNano",8);memcpy(p,"TF Card",7);memcpy(r,"066",3);}
static pn_status_t status(esp_err_t r){return r==ESP_OK?PN_OK:r==ESP_ERR_NO_MEM?PN_NO_MEMORY:r==ESP_ERR_NOT_FINISHED?PN_BUSY:PN_IO;}
#if CONFIG_IDF_TARGET_ESP32S31
// 模拟开关只在上电时配置一次；之后仅改电平，避免 USB 切换瞬间复位 IO。
// Configure the analog-switch GPIO once; only change its level afterwards to avoid a glitch.
static void ana_sw_set(bool high){
    static bool ready;
    if(!ready){gpio_reset_pin(PN_USB_ANA_SW_GPIO);gpio_set_direction(PN_USB_ANA_SW_GPIO,GPIO_MODE_OUTPUT);ready=true;}
    gpio_set_level(PN_USB_ANA_SW_GPIO,high?1:0);
}
// S31 的 OTG 只有 UTMI PHY；USJ 是独立的 FSLS PHY，二者不共用 PHY，只共用板级 USB-C。
// 这里显式持有 UTMI，退出时可确定性释放；TinyUSB 用 skip_setup 避免重复 usb_new_phy。
// 注意：S31 无 FSLS PHY，USB_PHY_TARGET_INT 会被 usb_phy.c 拒绝（ESP_ERR_NOT_SUPPORTED）。
// S31 OTG exposes only the UTMI PHY; USJ has its own FSLS PHY. They share the board USB-C,
// not a PHY. Own UTMI explicitly for a deterministic release and tell TinyUSB to skip setup.
// Note: S31 has no FSLS PHY, so USB_PHY_TARGET_INT is rejected by usb_phy.c.
static pn_status_t phy_handover_otg(void){
    esp_err_t r=ESP_OK;
    if(board.otg){r=usb_del_phy(board.otg);if(r!=ESP_OK)return status(r);board.otg=NULL;}
    const usb_phy_config_t config={
        .controller=USB_PHY_CTRL_OTG,
        .target=USB_PHY_TARGET_UTMI,
        .otg_mode=USB_OTG_MODE_DEVICE,
        .otg_speed=USB_PHY_SPEED_HIGH,
    };
    r=usb_new_phy(&config,&board.otg);
    ESP_LOGI(TAG,"USBDBG: phy handover target=UTMI result=%s",esp_err_to_name(r));
    if(r!=ESP_OK){board.otg=NULL;return status(r);}
    return PN_OK;
}
static void usb_mux_to_otg(void){
    board.usj_released=true;
    ESP_LOGI(TAG,"USBDBG: serial_jtag released=%d",board.usj_released);
    usb_serial_jtag_ll_phy_enable_pad(false);
    ana_sw_set(false);
    board.mux_otg=true;
    ESP_LOGI(TAG,"USBDBG: usb mux=OTG (GPIO%d=0)",PN_USB_ANA_SW_GPIO);
}
static void usb_mux_to_usj(void){
    // 与官方 S31 固件一致：先断开 USJ pad，切回模拟开关，等主机卸掉 MSC 后再重新枚举。
    // Match the official S31 firmware: detach USJ pads, flip the mux, let the host drop MSC,
    // then re-enumerate USB-Serial-JTAG.
    usb_serial_jtag_ll_enable_bus_clock(true);
    usb_serial_jtag_ll_phy_enable_pad(false);
    ana_sw_set(true);
    board.mux_otg=false;
    vTaskDelay(pdMS_TO_TICKS(250));
    usb_serial_jtag_ll_phy_set_defaults();
    usb_serial_jtag_ll_phy_enable_pad(true);
    board.usj_released=false;
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_LOGI(TAG,"USBDBG: serial_jtag released=%d",board.usj_released);
}
#endif
static pn_status_t unmount_local(void *ctx){
    (void)ctx;board.remount_started=false;
    pn_status_t presence=pn_device_card_presence();if(presence!=PN_OK)return presence;
    read_pico_sd_info_t card={0};if(read_pico_sd_get_info(&card)!=ESP_OK || !card.mounted)return PN_IO;
    esp_err_t r=read_pico_sd_sync();if(r!=ESP_OK)return status(r);
    // BSP同步后必须确认VFS路径已注销；旧挂载仍存在时绝不启动另一SD owner。
    // Confirm VFS removal after BSP sync; never start another SD owner while the old mount remains.
    uint64_t total,free_bytes;r=esp_vfs_fat_info("/sdcard",&total,&free_bytes);
    return r==ESP_ERR_INVALID_STATE?PN_OK:PN_IO;
}
static pn_status_t start_msc(void *ctx){
    (void)ctx;if(board.host || board.msc || board.usb || board.storage)return PN_BUSY;
    pn_status_t presence=pn_device_card_presence();if(presence!=PN_OK)return presence;
    sdmmc_host_t host=SDMMC_HOST_DEFAULT();host.max_freq_khz=READ_PICO_SD_FREQ_KHZ;
    // 与 pn_board_sd.c 共用同一份引脚真值：S31 的 SD 在 CLK=24/CMD=25/D0..D3=20..23。
    // 上游 1.2.7 的 38/42/44 是 ESP32-S3 断码，按它重配 slot 会把已挂载的卡打掉。
    sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();slot.width=READ_PICO_SD_WIDTH;
    slot.clk=READ_PICO_SD_PIN_CLK;slot.cmd=READ_PICO_SD_PIN_CMD;
    slot.d0=READ_PICO_SD_PIN_D0;slot.d1=READ_PICO_SD_PIN_D1;slot.d2=READ_PICO_SD_PIN_D2;slot.d3=READ_PICO_SD_PIN_D3;
    slot.cd=slot.wp=GPIO_NUM_NC;
    esp_err_t r=sdmmc_host_init();if(r!=ESP_OK)return status(r);board.host=true;
    r=sdmmc_host_init_slot(host.slot,&slot);if(r!=ESP_OK)return status(r);
    board.card=calloc(1,sizeof *board.card);if(!board.card)return PN_NO_MEMORY;
    r=sdmmc_card_init(&host,board.card);if(r!=ESP_OK)return status(r);
    tinyusb_msc_driver_config_t msc={.user_flags.auto_mount_off=1};r=tinyusb_msc_install_driver(&msc);if(r!=ESP_OK)return status(r);board.msc=true;
    tinyusb_msc_storage_config_t storage={.medium.card=board.card,.mount_point=TINYUSB_MSC_STORAGE_MOUNT_USB,.fat_fs={.do_not_format=true,.config.max_files=4}};
    r=tinyusb_msc_new_storage_sdmmc(&storage,&board.storage);if(r!=ESP_OK)return status(r);
#if CONFIG_IDF_TARGET_ESP32S31
    // USB-Serial-JTAG 是独立 PHY，但和 OTG 共用同一个 USB-C；PHY 由本层显式持有。
    // USB-Serial-JTAG has its own PHY but shares the USB-C connector with OTG; own the PHY here.
    r=phy_handover_otg();if(r!=PN_OK)return r;
#endif
    tinyusb_config_t config=TINYUSB_DEFAULT_CONFIG();
#ifndef PN_USB_BOARD_STUB
    uint8_t mac[6];r=esp_efuse_mac_get_default(mac);if(r!=ESP_OK)goto fail;
    snprintf(serial_number,sizeof serial_number,"%02X%02X%02X%02X%02X%02X",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    config.descriptor.string=usb_strings;config.descriptor.string_count=5;
#endif
#if CONFIG_IDF_TARGET_ESP32S31
    config.phy.skip_setup=true; // PHY 已由 phy_handover_otg() 持有 / PHY already owned above
#endif
    portENTER_CRITICAL(&gate_lock);accepting=true;portEXIT_CRITICAL(&gate_lock);
    r=tinyusb_driver_install(&config);
    if(r!=ESP_OK)goto fail_install;
    board.usb=true;
#if CONFIG_IDF_TARGET_ESP32S31
    // 先软断开，待主机确认 D+ 释放后再把共享口切给 OTG，最后软连接，避免半初始化时被枚举。
    // Soft-disconnect first, route the shared connector to OTG after the host sees D+ release,
    // then soft-connect so the host only enumerates a fully prepared MSC device.
    (void)tud_disconnect();
    vTaskDelay(pdMS_TO_TICKS(250));
    usb_mux_to_otg();
    vTaskDelay(pdMS_TO_TICKS(100));
    (void)tud_connect();
#endif
    board.disconnected_at=0;return PN_OK;
fail_install:
    (void)fence_callbacks();
fail:
#if CONFIG_IDF_TARGET_ESP32S31
    // 安装失败时 PHY 已不在 TinyUSB 手里；显式释放，失败则留给 stop_msc 重试。
    // On install failure TinyUSB does not own the PHY; release it explicitly, and leave a
    // failed release to stop_msc for a retry instead of leaking or double-freeing the handle.
    if(board.otg){esp_err_t released=usb_del_phy(board.otg);if(released==ESP_OK)board.otg=NULL;else if(r==ESP_OK)r=released;}
#endif
    return status(r);
}
static pn_status_t stop_msc(void *ctx,uint64_t now){
    (void)ctx;bool idle=fence_callbacks();
    if(board.usb && !board.disconnected_at){tud_disconnect();board.disconnected_at=now+1u;return PN_BUSY;}
    if(!idle || (board.usb && now+1u-board.disconnected_at<150u))return PN_BUSY;
    // 库只在异步写入计数为零时删除storage；BUSY保持卡/PHY所有权供下次poll。
    // The library deletes storage only with zero deferred writes; BUSY retains card/PHY ownership for the next poll.
    esp_err_t r;
    if(board.storage){r=tinyusb_msc_delete_storage(board.storage);if(r==ESP_ERR_INVALID_STATE)return PN_BUSY;if(r!=ESP_OK)return status(r);board.storage=NULL;}
    if(board.usb){r=tinyusb_driver_uninstall();if(r!=ESP_OK)return status(r);board.usb=false;}
#if CONFIG_IDF_TARGET_ESP32S31
    // TinyUSB 用了 skip_setup，PHY 句柄仍在本层；先释放 OTG，再恢复 USJ 与模拟开关。
    // TinyUSB ran with skip_setup, so release the OTG PHY here, then restore USJ and the mux.
    // 即使释放失败也先恢复控制台：模拟开关已隔离 OTG，下一次 start 会再次 usb_del_phy()。
    // Restore the console even if the release fails: the mux isolates OTG, and the next start
    // retries usb_del_phy() with the same handle.
    r=ESP_OK;
    if(board.otg){r=usb_del_phy(board.otg);if(r==ESP_OK)board.otg=NULL;}
    if(board.mux_otg || board.usj_released)usb_mux_to_usj();
    if(r!=ESP_OK)return status(r);
#endif
    if(board.msc){r=tinyusb_msc_uninstall_driver();if(r!=ESP_OK)return status(r);board.msc=false;}
    if(board.host){r=sdmmc_host_deinit();if(r!=ESP_OK)return status(r);board.host=false;}
    free(board.card);board.card=NULL;board.disconnected_at=0;return PN_OK;
}
static pn_status_t remount_local(void *ctx){
    (void)ctx;if(pn_device_card_presence()==PN_STALE_MEDIA)return PN_STALE_MEDIA;
    if(!board.remount_started){esp_err_t r=read_pico_sd_remount();if(r!=ESP_OK && r!=ESP_ERR_NOT_FINISHED)return status(r);board.remount_started=true;}
    read_pico_sd_info_t card={0};esp_err_t r=read_pico_sd_get_info(&card);
    return r==ESP_ERR_NOT_FINISHED?PN_BUSY:r==ESP_OK && card.mounted?PN_OK:PN_IO;
}
static bool connected(void *ctx){(void)ctx;return board.usb && !board.disconnected_at && tud_mounted();}
pn_device_usb_port_t pn_device_usb_board_port(void){return (pn_device_usb_port_t){.unmount=unmount_local,.start=start_msc,.stop=stop_msc,.remount=remount_local,.connected=connected};}
#else
pn_device_usb_port_t pn_device_usb_board_port(void){return (pn_device_usb_port_t){0};}
#endif
