set(CZ_ROOT "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/display/epdiy")
file(GLOB CZ_ROOT_SRCS    "${CZ_ROOT}/*.c")
file(GLOB CZ_COMMON_SRCS  "${CZ_ROOT}/output_common/*.c")
file(GLOB CZ_LCD_SRCS     "${CZ_ROOT}/output_lcd/*.c")
file(GLOB CZ_PANEL_SRCS   "${CZ_ROOT}/panel/*.c")
file(GLOB CZ_TPS_SRCS     "${CZ_ROOT}/tps65185/*.c")
file(GLOB CZ_WAVE_SRCS    "${CZ_ROOT}/waveforms/*.c")
file(GLOB CZ_ADAPTER_SRCS "${CMAKE_CURRENT_LIST_DIR}/adapter/*.c")
file(GLOB CZ_TOUCH_SRCS   "${CMAKE_CURRENT_LIST_DIR}/touch/*.c")
file(GLOB CZ_CC_SRCS      "${CMAKE_CURRENT_LIST_DIR}/infra/tasks/*.cc" "${CMAKE_CURRENT_LIST_DIR}/input/*.cc")
file(GLOB CZ_CC_STORAGE   "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/storage/sdmmc/*.cc")
file(GLOB CZ_I2C_SRCS     "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/bus/i2c/*.c")
# 该文件依赖 ESP Component Manager 的 esp_io_expander（本工程未引入，改用 tca9555）
list(REMOVE_ITEM CZ_I2C_SRCS "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/bus/i2c/i2c_device_adapters.c")
file(GLOB CZ_SD_SRCS      "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/storage/sdmmc/*.c")
file(GLOB CZ_INFRA_SRCS   "${CMAKE_CURRENT_LIST_DIR}/infra/tasks/*.c")
file(GLOB CZ_IO_SRCS     "${CMAKE_CURRENT_LIST_DIR}/cloudzao/boards/common/io/pca9555/*.c")

idf_component_register(
    SRCS ${CZ_ROOT_SRCS} ${CZ_COMMON_SRCS} ${CZ_LCD_SRCS}
         ${CZ_PANEL_SRCS} ${CZ_TPS_SRCS} ${CZ_WAVE_SRCS} ${CZ_ADAPTER_SRCS}
         ${CZ_I2C_SRCS} ${CZ_SD_SRCS} ${CZ_INFRA_SRCS} ${CZ_IO_SRCS} ${CZ_TOUCH_SRCS} ${CZ_CC_SRCS} ${CZ_CC_STORAGE}
    INCLUDE_DIRS
        "."
        "cloudzao"
        "cloudzao/boards/common/display/epdiy"
        "cloudzao/boards/common/display/epdiy/output_common"
        "cloudzao/boards/common/display/epdiy/output_lcd"
        "cloudzao/boards/common/display/epdiy/panel"
        "cloudzao/boards/common/display/epdiy/tps65185"
        "cloudzao/boards/common/display/epdiy/waveforms"
        "adapter"
        "touch"
        "input"
        "infra/tasks"
        "cloudzao/boards/common/io/pca9555"
    REQUIRES
        esp_driver_gpio esp_driver_rmt esp_driver_i2c esp_adc hal esp_hal_lcd esp_hal_i2s esp_lcd
        esp_timer spi_flash esp_mm esp_psram fatfs sdmmc
)



