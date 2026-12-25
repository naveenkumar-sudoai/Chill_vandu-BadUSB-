#include "board/board.h"

#include "hardware/gpio.h"
#include "pico/stdlib.h"

static void safe_input_pullup(uint gpio) {
    gpio_init(gpio);
    gpio_set_dir(gpio, GPIO_IN);
    gpio_pull_up(gpio);
}

void chill_board_init(void) {
    // LEDs first: active-low, so drive high (off) before making outputs to
    // avoid a visible power-on flash.
    const uint leds[] = {BOARD_LED_RED_GPIO, BOARD_LED_BLUE_GPIO,
                         BOARD_LED_GREEN_GPIO};
    for (size_t i = 0; i < sizeof(leds) / sizeof(leds[0]); ++i) {
        gpio_put(leds[i], 1);
        gpio_init(leds[i]);
        gpio_set_dir(leds[i], GPIO_OUT);
        gpio_put(leds[i], 1);
    }

    // Buttons: active-low, no external pull-ups on the PCB.
    safe_input_pullup(BOARD_SW_MODE1_GPIO);
    safe_input_pullup(BOARD_SW_MODE2_GPIO);
    safe_input_pullup(BOARD_SW_MODE3_GPIO);

    // microSD card detect has no external pull-up.
    safe_input_pullup(BOARD_SD_CD_GPIO);

    // Optional I2C header: external 4.7 kOhm pulls are fitted, but internal
    // pulls are harmless and keep the bus defined when nothing is attached.
    safe_input_pullup(BOARD_I2C_SDA_GPIO);
    safe_input_pullup(BOARD_I2C_SCL_GPIO);

    // SD D1/D2 are unused in 1-bit SPI mode.  External 10 kOhm pulls are
    // fitted; configure them as inputs so they are never driven.
    safe_input_pullup(BOARD_SD_D1_GPIO);
    safe_input_pullup(BOARD_SD_D2_GPIO);

    // SD chip-select idle high before the PIO SD driver takes ownership.
    gpio_put(BOARD_SD_CS_GPIO, 1);
    gpio_init(BOARD_SD_CS_GPIO);
    gpio_set_dir(BOARD_SD_CS_GPIO, GPIO_OUT);
    gpio_put(BOARD_SD_CS_GPIO, 1);

    // GPIO0 is QSPI SS and BOOTSEL1.  It is owned by the boot ROM and the
    // Pico SDK flash driver; never touch it here.

    // GPIO6-8, 21-23 and 27-29 are unconnected.  Leave them untouched.
}

void chill_board_init_optional_io(void) {
    // Reserved hook for an optional I2C/OLED peripheral.  The default
    // firmware intentionally does not require or probe J1, so this is a
    // no-op.  Keeping it as a function documents the wiring without driving
    // the shared button/LED/QSPI pins.
}
