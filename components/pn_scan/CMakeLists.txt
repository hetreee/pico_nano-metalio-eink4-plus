idf_component_register(
    SRCS "pn_scan.c"
    INCLUDE_DIRS "include"
    REQUIRES pn_display pn_ui pn_epd_cloudzao pn_edc
)
