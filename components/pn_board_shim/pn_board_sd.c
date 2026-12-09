/*
 * pn_board_sd.c — SD 卡挂载（pico_nano 期望的 read_pico_sd_* 接口）
 *
 * 硬件（本机实测）：CLK=24, CMD=25, D0..D3=20..23，4-bit / 40 MHz。
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"

#include "read_pico_sd.h"

#define TAG "pn_sd"

#define SD_MOUNT_POINT  "/sdcard"

static sdmmc_card_t *s_card;
static bool          s_mounted;

esp_err_t pn_board_sd_mount(void) {
    if (s_mounted && s_card) return ESP_OK;

    const sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_host_t cfg_host = host;
    cfg_host.max_freq_khz = READ_PICO_SD_FREQ_KHZ;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = READ_PICO_SD_WIDTH;
    slot.clk = READ_PICO_SD_PIN_CLK;
    slot.cmd = READ_PICO_SD_PIN_CMD;
    slot.d0 = READ_PICO_SD_PIN_D0;
    slot.d1 = READ_PICO_SD_PIN_D1;
    slot.d2 = READ_PICO_SD_PIN_D2;
    slot.d3 = READ_PICO_SD_PIN_D3;

    const esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files = 8,
        .allocation_unit_size = 16 * 1024,
    };

    const esp_err_t err =
        esp_vfs_fat_sdmmc_mount(SD_MOUNT_POINT, &cfg_host, &slot, &mount_cfg, &s_card);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mount failed: %s", esp_err_to_name(err));
        s_mounted = false;
        return err;
    }
    s_mounted = true;
    ESP_LOGI(TAG, "mounted at %s", SD_MOUNT_POINT);

    /* pico_nano 的书库/字体目录（不存在则创建，已存在忽略 EEXIST） */
    static const char *const dirs[] = {
        SD_MOUNT_POINT "/piconano",
        SD_MOUNT_POINT "/piconano/books",
        SD_MOUNT_POINT "/piconano/fonts",
    };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        if (mkdir(dirs[i], 0777) != 0 && errno != EEXIST)
            ESP_LOGW(TAG, "mkdir %s failed: errno=%d", dirs[i], errno);
    }
    return ESP_OK;
}

/* ---------------------------------------------------- read_pico_sd_* 接口 */

esp_err_t read_pico_sd_start_probe(void) { return pn_board_sd_mount(); }

esp_err_t read_pico_sd_get_info(read_pico_sd_info_t *info) {
    if (!info) return ESP_ERR_INVALID_ARG;
    const esp_err_t err = pn_board_sd_mount();
    if (err != ESP_OK) return err;

    memset(info, 0, sizeof *info);
    info->present = true;
    info->mounted = true;
    strncpy(info->name, "SD", sizeof info->name - 1);
    info->capacity_bytes = (uint64_t)s_card->csd.capacity * s_card->csd.sector_size;
    return ESP_OK;
}

esp_err_t read_pico_sd_remount(void) {
    if (s_mounted) return ESP_OK;
    return pn_board_sd_mount();
}

/* USB MSC 交接前必须真正卸载：只 flush 不 unregister 会让
 * device_usb_board.c:unmount_local 的 esp_vfs_fat_info("/sdcard") 校验失败（PN_IO），
 * MSC 也无法独占 SDMMC。卸载同时释放 card 与 SDMMC host，交接方随后自行 init。 */
esp_err_t read_pico_sd_sync(void) {
    if (!s_mounted || !s_card) return ESP_OK;

    const esp_err_t err = esp_vfs_fat_sdcard_unmount(SD_MOUNT_POINT, s_card);
    /* 成功路径下 card 结构由 IDF 释放；失败也必须丢弃句柄，恢复只走 remount。 */
    s_card = NULL;
    s_mounted = false;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "unmount %s: %s", SD_MOUNT_POINT, esp_err_to_name(err));
    }
    return err;
}

esp_err_t read_pico_sd_format(void) { return ESP_ERR_NOT_SUPPORTED; }

bool read_pico_sd_present(void) { return s_mounted || pn_board_sd_mount() == ESP_OK; }
