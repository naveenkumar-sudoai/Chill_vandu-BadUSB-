/*
 * Pico SDK board definition for Chill Vandu Rev 2.0.
 *
 * This file is included by the Pico SDK build system and by compiled
 * translation units.  It is intentionally limited to preprocessor
 * definitions, matching the Pico SDK board-header convention.
 *
 * USB D+/D- are the dedicated RP2040 pins (package pins 47/46); they are
 * not GPIOs and must never be remapped.
 */

#ifndef _BOARDS_CHILL_VANDU_REV2_H
#define _BOARDS_CHILL_VANDU_REV2_H

pico_board_cmake_set(PICO_PLATFORM, rp2040)

// For board detection.
#define CHILL_VANDU_REV2
#define CHILL_VANDU_REV2_PICO_SDK

// --- UART (none brought out on the board) ---
#ifndef PICO_DEFAULT_UART
#define PICO_DEFAULT_UART 0
#endif
#ifndef PICO_DEFAULT_UART_TX_PIN
#define PICO_DEFAULT_UART_TX_PIN -1
#endif
#ifndef PICO_DEFAULT_UART_RX_PIN
#define PICO_DEFAULT_UART_RX_PIN -1
#endif

// --- Status LEDs (active-low, driven directly by the MCU) ---
// The firmware owns the LED state machine in board/board.c.  Do not let
// Pico SDK helpers drive them, hence the -1 sentinel.
#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN -1
#endif

// --- Reserved optional I2C expansion header J1 ---
// GPIO16 = SDA (I2C0), GPIO17 = SCL (I2C0).  External 4.7 kOhm pulls
// are fitted on the board.  The firmware works with nothing attached.
#ifndef PICO_DEFAULT_I2C
#define PICO_DEFAULT_I2C 0
#endif
#ifndef PICO_DEFAULT_I2C_SDA_PIN
#define PICO_DEFAULT_I2C_SDA_PIN 16
#endif
#ifndef PICO_DEFAULT_I2C_SCL_PIN
#define PICO_DEFAULT_I2C_SCL_PIN 17
#endif

// --- microSD wiring (SPI1 pin functions are the real hardware mapping; the
// firmware itself uses a PIO SPI engine, see storage/sd_spi.pio) ---
#ifndef PICO_DEFAULT_SPI
#define PICO_DEFAULT_SPI 1
#endif
#ifndef PICO_DEFAULT_SPI_SCK_PIN
#define PICO_DEFAULT_SPI_SCK_PIN 10
#endif
#ifndef PICO_DEFAULT_SPI_TX_PIN
#define PICO_DEFAULT_SPI_TX_PIN 11
#endif
#ifndef PICO_DEFAULT_SPI_RX_PIN
#define PICO_DEFAULT_SPI_RX_PIN 12
#endif
#ifndef PICO_DEFAULT_SPI_CSN_PIN
#define PICO_DEFAULT_SPI_CSN_PIN 15
#endif

// --- QSPI flash (W25Q128JV, 16 MiB) ---

// W25Q080-compatible boot2 stage 2 works with the W25Q128JV in QSPI mode.
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1

#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif

pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (16 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif

// The board uses a RW2040 B0/B1 or newer.  Keep the B0 workarounds enabled
// for compatibility; they are harmless on B2 silicon.
#ifndef PICO_RP2040_B0_SUPPORTED
#define PICO_RP2040_B0_SUPPORTED 1
#endif

/*
 * Deliberately NOT defined:
 *
 *   PICO_SMPS_MODE_PIN   - no SMPS mode pin is wired (the LDO is fixed 3.3 V).
 *   PICO_VBUS_PIN        - VBUS is not routed to a GPIO.
 *   PICO_VSYS_PIN        - VSYS is not routed to a GPIO/ADC.
 *   PICO_RP2040_USB_DEVICE_ENUMERATION_FIX
 *       The RP2040-E5 workaround commandeers GPIO15 for USB D+ forcing.
 *       GPIO15 is the microSD chip-select on this board, so the workaround
 *       must remain disabled.  See docs/HARDWARE.md.
 */

#endif
