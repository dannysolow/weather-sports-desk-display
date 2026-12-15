idf_component_register(
    SRCS "sched_json.c" "sched_view.c"
    INCLUDE_DIRS "include"
    REQUIRES core
    PRIV_REQUIRES json wx)
