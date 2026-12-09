# 主组件只挂 pico_nano 应用层；旧驱动验证外壳已退出构建
idf_component_register(
    SRCS ""
    INCLUDE_DIRS "."
    REQUIRES pn_main
)
