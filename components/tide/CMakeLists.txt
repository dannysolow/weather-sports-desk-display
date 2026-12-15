idf_component_register(
    SRCS "tide.c" "tide_view.c"
    INCLUDE_DIRS "include"
    REQUIRES core
    PRIV_REQUIRES json)
