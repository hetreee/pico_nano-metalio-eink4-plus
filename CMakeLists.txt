cmake_minimum_required(VERSION 3.22)

# 与上游 v1.3.6 的刻意差异（阶段 1）：上游根 CMakeLists 在 SDKCONFIG_DEFAULTS 缺省时
# 会自动叠加 sdkconfig.ble-turner；本移植仓暂不自动叠加，保证现有 sdkconfig 与
# BLE-OFF 构建完全不变。需要 BLE 构建时显式传入（不要依赖默认值）：
#   idf.py -DPN_BLE_TURNER_BUILD=ON -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.ble-turner" build
# Deliberate divergence from upstream v1.3.6 (phase 1): upstream auto-layers
# sdkconfig.ble-turner when SDKCONFIG_DEFAULTS is unset; this port keeps the existing
# sdkconfig and BLE-OFF build untouched. Pass both -D flags explicitly for a BLE build.

# 版本单一来源：与上游一致，取自 components/pn_core/include/pn_brand.h
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/components/pn_core/include/pn_brand.h" PN_VERSION_LINE
     REGEX "^#define PN_PRODUCT_VERSION \"[0-9.]+\"")
string(REGEX REPLACE "^#define PN_PRODUCT_VERSION \"([0-9.]+)\".*$" "\\1"
       PN_PRODUCT_VERSION "${PN_VERSION_LINE}")
if(NOT PN_PRODUCT_VERSION MATCHES "^[0-9]+(\\.[0-9]+)*$")
    message(FATAL_ERROR "PN_PRODUCT_VERSION missing from pn_brand.h")
endif()
set(PROJECT_VER "${PN_PRODUCT_VERSION}")

# 诊断镜像加 -diag 后缀，设置页与串口可区分（与上游一致）
option(PN_DIAG_IMAGE "Build the serial-test diagnostic image" OFF)
if(PN_DIAG_IMAGE)
    set(PROJECT_VER "${PN_PRODUCT_VERSION}-diag")
endif()

# 蓝牙翻页器构建开关（对齐上游 v1.3.6）：仅显式启用或叠加 sdkconfig.ble-turner 时
# 引入 bt/nimble 依赖；默认关闭，BLE-OFF 构建保持零开销。
# BLE page-turner build switch (aligned with upstream v1.3.6): pull in bt/nimble only
# when explicitly enabled or when sdkconfig.ble-turner is layered; BLE-off stays zero-cost.
option(PN_BLE_TURNER_BUILD "Include the bt component for BLE page-turner builds" OFF)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_LIST_DIR}/components/pn_core/include/pn_brand.h")

add_compile_options(-Wno-missing-field-initializers)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)

project(pico_nano VERSION ${PN_PRODUCT_VERSION})

if(NOT IDF_VERSION_MAJOR EQUAL 6 OR NOT IDF_VERSION_MINOR EQUAL 1)
    message(FATAL_ERROR "pico_nano requires ESP-IDF v6.1")
endif()

# 热路径保持 O2（与上游一致，组件列表按本移植仓实际存在的裁剪）
foreach(pn_hot_component IN ITEMS pn_main pn_core pn_display pn_expat pn_font pn_format
        pn_freetype pn_image pn_jpeg pn_littlefs pn_reader pn_spng pn_storage pn_text
        pn_ui pn_zlib epdiy pn_epd_cloudzao)
    idf_component_get_property(pn_hot_library ${pn_hot_component} COMPONENT_LIB)
    if(pn_hot_library)
        target_compile_options(${pn_hot_library} PRIVATE -O2)
    endif()
endforeach()
