idf_component_register(
    SRCS "wx_json.c" "wx_view.c"
    INCLUDE_DIRS "include"
    REQUIRES core
    PRIV_REQUIRES json)
