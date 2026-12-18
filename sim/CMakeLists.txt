# Desktop simulator: renders every screen with sample data to PNG files, and runs
# the unit tests. No SDL or display needed.
#   cmake -S sim -B build-sim && cmake --build build-sim && ctest --test-dir build-sim
#   build-sim/render_screens out/       # writes out/*.png
cmake_minimum_required(VERSION 3.16)
project(display_sim C)
set(CMAKE_C_STANDARD 11)

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
set(LVGL_DIR ${ROOT}/components/lvgl)

file(GLOB_RECURSE LVGL_SRC ${LVGL_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SRC})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

add_library(cjson STATIC ${ROOT}/third_party/cJSON/cJSON.c)
target_include_directories(cjson PUBLIC ${ROOT}/third_party/cJSON)

add_library(core STATIC ${ROOT}/components/core/fmt.c ${ROOT}/components/core/sun.c ${ROOT}/components/core/moon.c)
target_include_directories(core PUBLIC ${ROOT}/components/core/include)
target_link_libraries(core PUBLIC m)
target_compile_options(core PRIVATE -Wall -Wextra -Werror)

add_library(wx STATIC ${ROOT}/components/wx/wx_json.c ${ROOT}/components/wx/wx_view.c)
target_include_directories(wx PUBLIC ${ROOT}/components/wx/include)
target_link_libraries(wx PRIVATE cjson)
target_link_libraries(wx PUBLIC core)
target_compile_options(wx PRIVATE -Wall -Wextra -Werror)

add_library(sched STATIC ${ROOT}/components/sched/sched_json.c ${ROOT}/components/sched/sched_view.c)
target_include_directories(sched PUBLIC ${ROOT}/components/sched/include)
target_link_libraries(sched PRIVATE cjson wx)
target_link_libraries(sched PUBLIC core)
target_compile_options(sched PRIVATE -Wall -Wextra -Werror)

add_library(tide STATIC ${ROOT}/components/tide/tide.c ${ROOT}/components/tide/tide_view.c)
target_include_directories(tide PUBLIC ${ROOT}/components/tide/include)
target_link_libraries(tide PRIVATE cjson)
target_link_libraries(tide PUBLIC core)
target_compile_options(tide PRIVATE -Wall -Wextra -Werror)
add_library(garden STATIC ${ROOT}/components/garden/garden.c ${ROOT}/components/garden/quotes.c)
target_include_directories(garden PUBLIC ${ROOT}/components/garden/include)
target_link_libraries(garden PUBLIC core wx)
target_compile_options(garden PRIVATE -Wall -Wextra -Werror)

file(GLOB UI_FONTS ${ROOT}/components/ui/fonts/*.c)
add_library(ui STATIC ${ROOT}/components/ui/ui.c ${ROOT}/components/ui/splash_img.c ${ROOT}/components/ui/icons/wx_icons.c ${ROOT}/components/ui/icons/team_logos.c ${ROOT}/components/ui/icons/moon_icons.c ${UI_FONTS})
target_include_directories(ui PUBLIC ${ROOT}/components/ui/include ${ROOT}/components/ui/icons)
target_link_libraries(ui PUBLIC lvgl wx sched tide garden)
set_source_files_properties(${ROOT}/components/ui/ui.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wno-unused-parameter")

add_executable(render_screens render_screens.c ${ROOT}/main/pages.c)
target_include_directories(render_screens PRIVATE ${ROOT}/main)
target_link_libraries(render_screens ui core wx)
target_compile_definitions(render_screens PRIVATE FIXTURE_DIR="${CMAKE_CURRENT_LIST_DIR}/fixtures")

enable_testing()
add_executable(test_core test_core.c)
target_link_libraries(test_core core)
add_test(NAME core COMMAND test_core)
add_executable(test_wx test_wx.c)
target_link_libraries(test_wx wx)
add_test(NAME wx COMMAND test_wx ${CMAKE_CURRENT_LIST_DIR}/fixtures)

add_library(update STATIC ${ROOT}/components/update/release.c)
target_include_directories(update PUBLIC ${ROOT}/components/update/include)
target_link_libraries(update PRIVATE cjson)
target_compile_options(update PRIVATE -Wall -Wextra -Werror)
add_executable(test_release test_release.c)
target_link_libraries(test_release update)
add_test(NAME release COMMAND test_release ${CMAKE_CURRENT_LIST_DIR}/fixtures/release_latest.json)

add_executable(test_sched test_sched.c)
target_link_libraries(test_sched sched wx)
add_test(NAME sched COMMAND test_sched ${CMAKE_CURRENT_LIST_DIR}/fixtures)

add_executable(test_m3 test_m3.c)
target_link_libraries(test_m3 tide garden wx m)
add_test(NAME m3 COMMAND test_m3 ${CMAKE_CURRENT_LIST_DIR}/fixtures)
