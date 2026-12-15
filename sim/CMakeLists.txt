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

add_library(core STATIC ${ROOT}/components/core/fmt.c ${ROOT}/components/core/sun.c)
target_include_directories(core PUBLIC ${ROOT}/components/core/include)
target_link_libraries(core PUBLIC m)
target_compile_options(core PRIVATE -Wall -Wextra -Werror)

file(GLOB UI_FONTS ${ROOT}/components/ui/fonts/*.c)
add_library(ui STATIC ${ROOT}/components/ui/ui.c ${UI_FONTS})
target_include_directories(ui PUBLIC ${ROOT}/components/ui/include)
target_link_libraries(ui PUBLIC lvgl)
set_source_files_properties(${ROOT}/components/ui/ui.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wno-unused-parameter")

add_executable(render_screens render_screens.c ${ROOT}/main/pages.c)
target_include_directories(render_screens PRIVATE ${ROOT}/main)
target_link_libraries(render_screens ui core)

enable_testing()
add_executable(test_core test_core.c)
target_link_libraries(test_core core)
add_test(NAME core COMMAND test_core)

add_library(update STATIC ${ROOT}/components/update/release.c)
target_include_directories(update PUBLIC ${ROOT}/components/update/include)
target_link_libraries(update PRIVATE cjson)
target_compile_options(update PRIVATE -Wall -Wextra -Werror)
add_executable(test_release test_release.c)
target_link_libraries(test_release update)
add_test(NAME release COMMAND test_release ${CMAKE_CURRENT_LIST_DIR}/fixtures/release_latest.json)
