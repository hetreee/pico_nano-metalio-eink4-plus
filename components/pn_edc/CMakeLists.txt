# 压缩包资产：波形表 / 灰阶档位 / 残影策略 / 翻页配方 / 板级适配
idf_component_register(
    SRCS
        "wave/wave_tables.c"
        "display/edc_tier.c"
        "refresh/policy.c"
        "turn/turn_11band.c"
        "board/board_epd_adapter.c"
        "board/board_display_port.c"
    INCLUDE_DIRS
        "wave" "display" "refresh" "turn" "board"
)
