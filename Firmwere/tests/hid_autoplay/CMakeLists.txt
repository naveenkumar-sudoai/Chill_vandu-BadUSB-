cmake_minimum_required(VERSION 3.20)

# Standalone HID-only autoplay test image.  This is intentionally NOT part of
# the production firmware build; it is a disposable bench/test image.

get_filename_component(TEST_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
get_filename_component(FW_DIR "${TEST_DIR}/../.." ABSOLUTE)

if(NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH "${FW_DIR}/.deps/pico-sdk")
endif()

set(PICO_BOARD chill_vandu_rev2 CACHE STRING "" FORCE)
set(PICO_BOARD_HEADER_DIRS "${FW_DIR}/board" CACHE STRING "" FORCE)
set(PICO_STDIO_UART 0 CACHE BOOL "" FORCE)

include("${FW_DIR}/pico_sdk_import.cmake")

project(hid_autoplay C CXX ASM)

pico_sdk_init()

add_executable(hid_autoplay
    autoplay.c
    usb_descriptors.c
    ${FW_DIR}/board/board.c
    ${FW_DIR}/usb/hid_keyboard.c
    ${FW_DIR}/modes/hid_player.c
)

target_include_directories(hid_autoplay PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${FW_DIR}"
)

target_compile_definitions(hid_autoplay PRIVATE
    CFG_TUSB_OS=OPT_OS_PICO
    PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=0
)

target_link_libraries(hid_autoplay PRIVATE
    pico_stdlib
    pico_unique_id
    tinyusb_device
)
