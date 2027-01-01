cmake_minimum_required(VERSION 3.16)
project(defender_l663_gauge C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(DEFENDER_WERROR "Treat warnings as errors on Defender targets" OFF)
option(DEFENDER_SANITIZE "Enable AddressSanitizer + UndefinedBehaviorSanitizer on Defender targets (Unix/Clang/GCC)" OFF)
option(DEFENDER_COVERAGE "Enable gcov line/branch coverage instrumentation on Defender targets" OFF)

# Shared compile/link flags helper for all Defender C targets
function(defender_apply_flags target)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wno-unused-parameter -Wshadow -Wundef -Wstrict-prototypes
            $<$<BOOL:${DEFENDER_WERROR}>:-Werror>
        )
        if(DEFENDER_SANITIZE)
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
        endif()
        if(DEFENDER_COVERAGE)
            target_compile_options(${target} PRIVATE --coverage -O0 -g)
            target_link_options(${target} PRIVATE --coverage)
        endif()
    endif()
endfunction()

# LVGL v9 build options (pure C, no examples/demos/thorvg)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_INCLUDE_SIMPLE ON CACHE BOOL "" FORCE)
set(LV_LVGL_H_INCLUDE_SIMPLE ON CACHE BOOL "" FORCE)
set(LV_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/ui/lv_conf.h" CACHE PATH "" FORCE)

set(DEFENDER_UI_SOURCES
    ui/defender_logic.c
    ui/defender_topdown_img.c
    ui/ui_theme.c
    ui/ui_widgets.c
    ui/ui_page_onroad.c
    ui/ui_page_offroad.c
    ui/ui_page_chassis.c
    ui/ui_page_diagnostics.c
    ui/ui_modals.c
    ui/defender_ui.c
)

# Headless LVGL + Defender UI library (for automated tests & ESP-IDF parity)
add_subdirectory(third_party/lvgl)

add_library(defender_ui STATIC ${DEFENDER_UI_SOURCES})
target_include_directories(defender_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
)
target_link_libraries(defender_ui PUBLIC lvgl::lvgl)
if(UNIX)
    target_link_libraries(defender_ui PUBLIC m)
endif()
defender_apply_flags(defender_ui)

# Headless automated test suite + PNG screenshot dumper
enable_testing()
add_executable(defender_tests
    tests/test_defender_ui.c
)
target_link_libraries(defender_tests PRIVATE defender_ui)
defender_apply_flags(defender_tests)
add_test(NAME defender_ui_spec_suite COMMAND defender_tests)

# Pure-C firmware parser unit tests (OBDLink CX Mode 01/22/03, u-blox NEO-M9N NMEA, BNO085 IMU math)
add_executable(defender_firmware_tests
    tests/test_firmware_parsers.c
    firmware/main/obd_protocol.c
    firmware/main/nmea_parser.c
    firmware/main/imu_math.c
)
target_include_directories(defender_firmware_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/firmware/main"
)
if(UNIX)
    target_link_libraries(defender_firmware_tests PRIVATE m)
endif()
defender_apply_flags(defender_firmware_tests)
add_test(NAME defender_firmware_parser_suite COMMAND defender_firmware_tests)

# Native Windows interactive LVGL simulator (uses LVGL built-in Win32 driver)
if(WIN32)
    file(GLOB_RECURSE LVGL_WIN_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl/src/*.c"
    )
    add_library(lvgl_win STATIC ${LVGL_WIN_SOURCES})
    target_compile_definitions(lvgl_win PUBLIC
        LV_LVGL_H_INCLUDE_SIMPLE
        LV_CONF_INCLUDE_SIMPLE
        DEFENDER_USE_WINDOWS_DRIVER=1
    )
    target_include_directories(lvgl_win SYSTEM PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    )
    target_link_libraries(lvgl_win PUBLIC gdi32 user32 imm32 ole32)

    add_executable(defender_sim
        sim/lvgl_sdl/main.c
        ${DEFENDER_UI_SOURCES}
    )
    target_include_directories(defender_sim PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ui")
    target_link_libraries(defender_sim PRIVATE lvgl_win)
    defender_apply_flags(defender_sim)
endif()
