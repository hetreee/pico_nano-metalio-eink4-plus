/* SPDX-License-Identifier: Apache-2.0 */
#include "device_workbench.h"
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#include "freertos/FreeRTOS.h"
#include "driver/usb_serial_jtag.h"
#if CONFIG_PM_ENABLE
#include "esp_pm.h"
#endif
#include <string.h>

static bool active;
static pn_wb_stream_t stream;
#if CONFIG_PM_ENABLE
static esp_pm_lock_handle_t awake;
#endif
#if CONFIG_PN_TEST_CONSOLE
static portMUX_TYPE gate=portMUX_INITIALIZER_UNLOCKED;
static char latest[PN_WB_LINE];
static unsigned wanted_page;
static char focus_id[9];
void pn_device_workbench_diag_line(const char *line){
    size_t size=strlen(line)+1;
    portENTER_CRITICAL(&gate);
    if(active && size<=sizeof latest){
        const char *chosen=pn_wb_collect(&stream,line,wanted_page,focus_id);
        if(chosen)memcpy(latest,chosen,strlen(chosen)+1);
    }
    portEXIT_CRITICAL(&gate);
}
#else
static bool owned,discard;
static char line[PN_WB_LINE];
static size_t used;
#endif
bool pn_device_workbench_open(void){
    if(active)return true;
#if CONFIG_PN_TEST_CONSOLE
    if(!usb_serial_jtag_is_driver_installed())return false;
    portENTER_CRITICAL(&gate);latest[0]=0;wanted_page=0;focus_id[0]=0;stream=(pn_wb_stream_t){0};active=true;portEXIT_CRITICAL(&gate);
#else
    usb_serial_jtag_driver_config_t config={.rx_buffer_size=1024,.tx_buffer_size=256};
    owned=!usb_serial_jtag_is_driver_installed();
    if(owned && usb_serial_jtag_driver_install(&config)!=ESP_OK){owned=false;return false;}
    used=0;discard=false;stream=(pn_wb_stream_t){0};active=true;
#endif
#if CONFIG_PM_ENABLE
    if(esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"pn-wb",&awake)!=ESP_OK ||
       esp_pm_lock_acquire(awake)!=ESP_OK){
        if(awake){esp_pm_lock_delete(awake);awake=NULL;}
        pn_device_workbench_close();return false;
    }
#endif
    return true;
}
void pn_device_workbench_close(void){
    if(!active)return;
#if CONFIG_PN_TEST_CONSOLE
    portENTER_CRITICAL(&gate);active=false;latest[0]=0;portEXIT_CRITICAL(&gate);
#else
    active=false;
    if(owned){usb_serial_jtag_driver_uninstall();owned=false;}
#endif
#if CONFIG_PM_ENABLE
    if(awake){esp_pm_lock_release(awake);esp_pm_lock_delete(awake);awake=NULL;}
#endif
}
void pn_device_workbench_poll(pn_workbench_t *work,uint64_t now){
    if(!active)return;
#if CONFIG_PN_TEST_CONSOLE
    char snapshot[PN_WB_LINE];
    portENTER_CRITICAL(&gate);wanted_page=work->wanted_page;
    if(work->detail && !work->next_detail)memcpy(focus_id,work->slots[work->selected].id,sizeof focus_id);else focus_id[0]=0;
    memcpy(snapshot,latest,sizeof snapshot);latest[0]=0;portEXIT_CRITICAL(&gate);
    if(*snapshot)(void)pn_wb_receive(work,snapshot,now);
#else
    uint8_t data[128];
    for(unsigned i=0;i<4;i++){
        int n=usb_serial_jtag_read_bytes(data,sizeof data,0);
        if(n<=0)break;
        for(int j=0;j<n;j++){
            unsigned char c=data[j];
            if(c=='\n' || c=='\r'){
                line[used]=0;
                if(!discard && used){
                    const char *focus=work->detail && !work->next_detail?work->slots[work->selected].id:NULL;
                    const char *chosen=pn_wb_collect(&stream,line,work->wanted_page,focus);
                    if(chosen)(void)pn_wb_receive(work,chosen,now);
                }
                used=0;discard=false;
            }else if(!c || used>=sizeof line-1)discard=true;
            else line[used++]=(char)c;
        }
    }
#endif
}
