cmake_minimum_required(VERSION 3.20)

# Standalone FUN_troll HID bench image.  It is intentionally separate from
# the production firmware and does not link storage/config/USB MSC code.

get_filename_component(TROLL_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
get_filename_component(FW_DIR "${TROLL_DIR}/.." ABSOLUTE)

if(NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH "${FW_DIR}/.deps/pico-sdk")
endif()

set(PICO_BOARD chill_vandu_rev2 CACHE STRING "" FORCE)
set(PICO_BOARD_HEADER_DIRS "${FW_DIR}/board" CACHE STRING "" FORCE)
set(PICO_STDIO_UART 0 CACHE BOOL "" FORCE)

include("${FW_DIR}/pico_sdk_import.cmake")

project(fun_troll C CXX ASM)

pico_sdk_init()

add_executable(fun_troll
    fun_troll_main.c
    usb_descriptors.c
    ${FW_DIR}/board/board.c
    ${FW_DIR}/usb/hid_keyboard.c
    ${FW_DIR}/modes/hid_player.c
)

target_include_directories(fun_troll PRIVATE
    "${TROLL_DIR}"
    "${FW_DIR}"
)

target_compile_definitions(fun_troll PRIVATE
    CFG_TUSB_OS=OPT_OS_PICO
    PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=0
    CHILL_VANDU_FUN_TROLL=1
)

target_link_libraries(fun_troll PRIVATE
    pico_stdlib
    pico_unique_id
    tinyusb_device
)

pico_add_extra_outputs(fun_troll)
