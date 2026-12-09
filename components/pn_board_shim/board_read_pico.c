/* board_read_pico.c —— 为上游 1.2.7 应用层提供 epd_board_read_pico 定义
 *
 * 上游 main 在休眠快照里调用 epd_board_read_pico.set_ctrl(state,&mask)。
 * 本机由 CloudZao 驱动自行管理控制线，这里提供最小实现（记录状态即可）。
 */
#include <stdbool.h>
#include <stdint.h>

#include "epd_board.h"
#include "esp_log.h"

static const char *TAG = "board_rp";
static epd_ctrl_state_t s_ctrl;

static void br_init(uint32_t epd_row_width) { (void)epd_row_width; }

static void br_deinit(void) {}

static void br_set_ctrl(epd_ctrl_state_t *state, const epd_ctrl_state_t *const mask) {
    if (!state || !mask) return;
    s_ctrl = *state;
    ESP_LOGD(TAG, "set_ctrl latch=%d out=%d sth=%d mode=%d stv=%d",
             (int)state->ep_latch_enable, (int)state->ep_output_enable,
             (int)state->ep_sth, (int)state->ep_mode, (int)state->ep_stv);
}

static void br_poweron(epd_ctrl_state_t *state) { (void)state; }
static void br_poweroff(epd_ctrl_state_t *state) { (void)state; }
static void br_measure_vcom(epd_ctrl_state_t *state) { (void)state; }
static void br_set_vcom(int mV) { (void)mV; }
static float br_get_temperature(void) { return 25.0f; }

const EpdBoardDefinition epd_board_read_pico = {
    .init = br_init,
    .deinit = br_deinit,
    .set_ctrl = br_set_ctrl,
    .poweron = br_poweron,
    .measure_vcom = br_measure_vcom,
    .poweroff = br_poweroff,
    .set_vcom = br_set_vcom,
    .get_temperature = br_get_temperature,
};
