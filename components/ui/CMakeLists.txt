file(GLOB UI_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
idf_component_register(
    SRCS "ui.c" "splash_img.c" "icons/wx_icons.c" "icons/team_logos.c" "icons/moon_icons.c" ${UI_FONTS}
    INCLUDE_DIRS "include" "icons"
    REQUIRES lvgl wx sched tide garden)
