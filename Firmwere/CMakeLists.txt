cmake_minimum_required(VERSION 3.20)

# Keep the SDK and dependency checkout inside this project by default.
if(NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/.deps/pico-sdk")
endif()

# Board definitions provided by this project (board/chill_vandu_rev2.h).
set(PICO_BOARD "chill_vandu_rev2" CACHE STRING "Pico board name" FORCE)
set(PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/board"
    CACHE STRING "Board header search paths" FORCE)

# This board has no UART connector; stdio UART must not be compiled/linked.
set(PICO_STDIO_UART 0 CACHE BOOL "Disable UART stdio" FORCE)

include("${CMAKE_CURRENT_LIST_DIR}/pico_sdk_import.cmake")

# CXX is enabled because the Pico SDK's CMake tooling expects the C++
# compiler/link driver to be configured even though this application itself
# is written entirely in C.
project(chill_vandu_firmware C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

pico_sdk_init()

option(CHILL_VANDU_SIMPLE_BROWSER
       "Minimal three-button firmware (SW2=ChatGPT, SW4=PDF copy, SW3=config)"
       OFF)
if(CHILL_VANDU_SIMPLE_BROWSER)
    set(CHILL_VANDU_MAIN_SOURCE simple_browser_main.c)
else()
    set(CHILL_VANDU_MAIN_SOURCE main.c)
endif()

set(CHILL_VANDU_SOURCES
    ${CHILL_VANDU_MAIN_SOURCE}
    board/board.c
    config/config.c
    logging/logging.c
    storage/diskio.c
    storage/sd_spi.c
    storage/sd_card.c
    storage/storage.c
    storage/storage_flash.c
    ui/button.c
    ui/led.c
    ui/ui.c
    usb/usb_descriptors.c
    usb/usb.c
    usb/hid_keyboard.c
    usb/usb_msc.c
    usb/usb_cdc.c
    usb/cdc_cli.c
    modes/hid_player.c
    modes/mode1_action/mode1_action.c
    modes/mode2_action/mode2_action.c
    modes/mode3_editor/mode3_editor.c
    third_party/fatfs/ff.c
    third_party/fatfs/ffunicode.c
    third_party/fatfs/ffsystem.c
    third_party/pico_pio_spi/pio_spi.c
)

add_executable(chill_vandu_firmware ${CHILL_VANDU_SOURCES})

option(CHILL_VANDU_AUTOPLAY_BROWSER_TYPE
       "Test build: auto-arm Mode 2 browser_type on boot (not for production)"
       OFF)
if(CHILL_VANDU_AUTOPLAY_BROWSER_TYPE)
    target_compile_definitions(chill_vandu_firmware PRIVATE
        CHILL_VANDU_AUTOPLAY_BROWSER_TYPE=1)
endif()

pico_generate_pio_header(chill_vandu_firmware
    "${CMAKE_CURRENT_LIST_DIR}/third_party/pico_pio_spi/spi.pio")

# Local headers.
target_include_directories(chill_vandu_firmware PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/third_party/fatfs"
    "${CMAKE_CURRENT_LIST_DIR}/third_party/pico_pio_spi"
    "${CMAKE_CURRENT_LIST_DIR}/storage"
    "${CMAKE_CURRENT_LIST_DIR}/usb"
)

# The application uses TinyUSB directly rather than pico_stdio_usb.
target_compile_definitions(chill_vandu_firmware PRIVATE
    CFG_TUSB_OS=OPT_OS_PICO
    # RP2040's SCRATCH_Y is 4 KiB; the default stack lives there.  The
    # configuration parser is the deepest caller and needs under 2 KiB.
    PICO_STACK_SIZE=0x1000
    PICO_HEAP_SIZE=0x400
)

target_link_libraries(chill_vandu_firmware PRIVATE
    pico_stdlib
    pico_unique_id
    hardware_pio
    hardware_flash
    hardware_watchdog
    hardware_clocks
    hardware_sync
    tinyusb_device
)

# The RP2040-E5 USB enumeration workaround uses GPIO15, which is the microSD
# chip-select on this board.  Never enable it (and do not let a parent build
# accidentally define it).
target_compile_definitions(chill_vandu_firmware PRIVATE
    PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=0
)

if(CHILL_VANDU_SIMPLE_BROWSER)
    target_compile_definitions(chill_vandu_firmware PRIVATE
        CHILL_VANDU_ALWAYS_MSC=1
        CHILL_VANDU_FORCE_SD=1
        CHILL_VANDU_SD_DIAG=1)
endif()

pico_add_extra_outputs(chill_vandu_firmware)

# Keep the firmware clear of the QSPI fallback-config region.
add_custom_command(TARGET chill_vandu_firmware POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -DBIN_FILE=$<TARGET_FILE_DIR:chill_vandu_firmware>/chill_vandu_firmware.bin
        -DCFG_OFFSET=12582912
        -P "${CMAKE_CURRENT_LIST_DIR}/tools/check_firmware_size.cmake"
    VERBATIM
)
