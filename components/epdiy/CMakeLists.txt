# epdiy API 兼容层：把上游 API 转发到 CloudZao RISC-V 驱动
idf_component_register(
    SRCS pn_epd_compat.c
    INCLUDE_DIRS include
    REQUIRES pn_epd_cloudzao esp_lcd esp_driver_rmt esp_driver_i2c
)
