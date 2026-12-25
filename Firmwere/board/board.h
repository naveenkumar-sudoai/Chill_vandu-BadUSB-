/*
 * Chill Vandu Rev 2.0 hardware mapping.
 *
 * Only the verified pins from the Rev 2.0 design are named here.  GPIO6-8,
 * GPIO21-23 and GPIO27-29 are unconnected and are not touched by firmware.
 */

#ifndef CHILL_VANDU_BOARD_H
#define CHILL_VANDU_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- Status LEDs: active-low (anode -> 3V3, cathode -> resistor -> GPIO) ----
#define BOARD_LED_RED_GPIO    26u
#define BOARD_LED_BLUE_GPIO   25u
#define BOARD_LED_GREEN_GPIO  24u

// ---- Mode buttons: active-low to GND, internal pull-ups required ----
#define BOARD_SW_MODE1_GPIO   20u  // SW2
#define BOARD_SW_MODE2_GPIO   19u  // SW4
#define BOARD_SW_MODE3_GPIO   18u  // SW3

// ---- microSD slot: 1-bit SPI mode ----
#define BOARD_SD_CD_GPIO      9u   // card detect, no external pull-up
#define BOARD_SD_SCK_GPIO     10u
#define BOARD_SD_MOSI_GPIO    11u
#define BOARD_SD_MISO_GPIO    12u
#define BOARD_SD_D1_GPIO      13u  // unused in 1-bit SPI, pulled up externally
#define BOARD_SD_D2_GPIO      14u  // unused in 1-bit SPI, pulled up externally
#define BOARD_SD_CS_GPIO      15u

// ---- Optional I2C expansion header J1 ----
#define BOARD_I2C_SDA_GPIO    16u
#define BOARD_I2C_SCL_GPIO    17u

// ---- QSPI flash pins are fixed by the RP2040 boot ROM / Pico SDK ----
#define BOARD_QSPI_SS_GPIO    0u   // also BOOTSEL1 via R1; never drive it
#define BOARD_QSPI_SCLK_GPIO  1u
#define BOARD_QSPI_SD0_GPIO   2u
#define BOARD_QSPI_SD1_GPIO   3u
#define BOARD_QSPI_SD2_GPIO   4u
#define BOARD_QSPI_SD3_GPIO   5u

// Board-level initialization.  Must be called before any other board_* use.
// (Named chill_board_init to avoid clashing with the TinyUSB BSP's
// board_init symbol, which the Pico SDK also links.)
void chill_board_init(void);

// Debounced/reserved GPIO safe states for optional I2C and unused SD data
// lines.  Kept separate so late initialization never fights BOOTSEL1.
void chill_board_init_optional_io(void);

// Raw button read (true when pressed).  Debouncing lives in ui/button.c.
static inline bool board_button_raw(uint gpio) {
    return gpio_get(gpio) == 0;
}

// Raw card-detect read (true when a card is seated).  The socket switch
// shorts CD to GND; the internal pull-up is enabled in board_init().
static inline bool board_sd_card_present_raw(void) {
    return gpio_get(BOARD_SD_CD_GPIO) == 0;
}

#ifdef __cplusplus
}
#endif

#endif
