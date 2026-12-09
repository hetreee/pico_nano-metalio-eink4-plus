# 本机板级适配层：在 pn_epd/FT6336U/SD 之上实现 pico_nano 期望的 read_pico_* API
idf_component_register(
    SRCS pn_board_shim.c pn_board_sd.c pn_board_init.c pn_epd_timing.c pn_board_api.c tps_power.c tca9555.c tps65185.c fca9555.c board_read_pico.c read_pico_pmu.c pn_pmu_native.c pn_board_power.c pn_power_hold.c pn_wakekey.c pn_volkey.c pn_frontlight.c
    INCLUDE_DIRS include
    REQUIRES pn_epd_cloudzao epdiy e0470_epaper_waveform fatfs sdmmc esp_driver_sdmmc pn_littlefs driver esp_driver_ledc esp_driver_i2c esp_timer esp_hw_support
)
