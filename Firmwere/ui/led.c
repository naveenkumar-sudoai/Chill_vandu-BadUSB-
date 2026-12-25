#include "ui/led.h"

#include "board/board.h"
#include "hardware/gpio.h"

typedef enum {
    LED_MODE_OFF = 0,
    LED_MODE_SOLID,
    LED_MODE_ERROR,
} led_mode_t;

static led_mode_t s_mode;
static led_color_t s_solid_color;
static uint8_t s_error_code;
static uint32_t s_next_ms;
static uint8_t s_blinks_done;
static bool s_error_on;
static bool s_error_started;

static uint32_t led_gpio(led_color_t color) {
    switch (color) {
        case LED_RED:
            return BOARD_LED_RED_GPIO;
        case LED_BLUE:
            return BOARD_LED_BLUE_GPIO;
        case LED_GREEN:
            return BOARD_LED_GREEN_GPIO;
    }
    return BOARD_LED_RED_GPIO;
}

static void write_led(led_color_t color, bool on) {
    // Active-low: drive LOW to illuminate.
    gpio_put(led_gpio(color), on ? 0 : 1);
}

static void all_off(void) {
    write_led(LED_RED, false);
    write_led(LED_BLUE, false);
    write_led(LED_GREEN, false);
}

static void show_solid(led_color_t color) {
    all_off();
    write_led(color, true);
}

void led_init(void) {
    gpio_init(BOARD_LED_RED_GPIO);
    gpio_init(BOARD_LED_BLUE_GPIO);
    gpio_init(BOARD_LED_GREEN_GPIO);
    gpio_set_dir(BOARD_LED_RED_GPIO, GPIO_OUT);
    gpio_set_dir(BOARD_LED_BLUE_GPIO, GPIO_OUT);
    gpio_set_dir(BOARD_LED_GREEN_GPIO, GPIO_OUT);
    all_off();
    s_mode = LED_MODE_OFF;
    s_solid_color = LED_RED;
    s_error_code = LED_ERROR_NONE;
    s_error_on = false;
    s_error_started = false;
}

void led_set_off(void) {
    if (s_mode == LED_MODE_OFF) {
        return;
    }
    s_mode = LED_MODE_OFF;
    all_off();
}

void led_set_solid(led_color_t color) {
    if (s_mode == LED_MODE_SOLID && s_solid_color == color) {
        return;
    }
    s_mode = LED_MODE_SOLID;
    s_solid_color = color;
    show_solid(color);
}

void led_set_error(uint8_t code) {
    if (code == LED_ERROR_NONE) {
        led_set_off();
        return;
    }
    if (s_mode == LED_MODE_ERROR && s_error_code == code) {
        return;
    }
    s_mode = LED_MODE_ERROR;
    s_error_code = code;
    s_error_on = false;
    s_error_started = false;
    s_blinks_done = 0;
    all_off();
}

static bool reached(uint32_t now_ms, uint32_t deadline_ms) {
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

void led_task(uint32_t now_ms) {
    if (s_mode != LED_MODE_ERROR) {
        return;
    }

    if (!s_error_started) {
        s_error_started = true;
        s_error_on = false;
        s_blinks_done = 0;
        s_next_ms = now_ms;
        all_off();
    }

    if (!reached(now_ms, s_next_ms)) {
        return;
    }

    if (s_error_on) {
        // End of an ON pulse.
        all_off();
        s_error_on = false;
        ++s_blinks_done;
        if (s_blinks_done >= s_error_code) {
            s_blinks_done = 0;
            s_next_ms = now_ms + 1000u;
        } else {
            s_next_ms = now_ms + 120u;
        }
    } else {
        // End of an OFF interval: start the next blink.
        write_led(LED_RED, true);
        s_error_on = true;
        s_next_ms = now_ms + 120u;
    }
}
