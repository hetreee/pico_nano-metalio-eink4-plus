/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * pn_board_power.c — 本机软件关机脉冲（TCA9555 P1.3）。
 *
 * 中文：官方 CloudZao 固件在“关机”流程里先停外设、画关机页，再由
 * epd_board_adapter_pwr_key_pulse_train() 给开关机芯片发 P1.3 脉冲；
 * 本工程没有 CW32 PMU，按键长按 8 s 的强制断电必须由主机自己完成，
 * 因此直接复用同一个板级脉冲函数，避免另写一套电源时序。
 *
 * English: the vendor CloudZao firmware parks peripherals, paints the power-off
 * page and then pulses the power IC on P1.3 through
 * epd_board_adapter_pwr_key_pulse_train(). This project has no CW32 PMU, so the
 * 8 s power-key forced power-off must be run by the host; reusing the vendor
 * board pulse keeps one power sequence instead of inventing a second one.
 */

#include "pn_board_power.h"

#include "epd_board_adapter.h"
#include "pn_power_hold.h"

esp_err_t pn_board_power_off_pulse(void) {
    if (!epd_board_adapter_ioexp_ok()) return ESP_ERR_INVALID_STATE;
    /* 先放开电源保持，再发关机脉冲：keep 任务不会在脉冲串中途又把 P1.3 拉回低。
     * Release the hold before pulsing so the keep task cannot pull P1.3 back low in
     * the middle of the pulse train. */
    pn_power_hold_release("power_off");
    epd_board_adapter_pwr_key_pulse_train();
    /* 脉冲串结束后设备仍存活（开关机芯片没响应）：重新接管保持，避免保持一直放开。
     * Still alive after the train: re-arm so a failed shutdown keeps the rails held. */
    (void)pn_power_hold_assert("pulse_done");
    return ESP_OK;
}
