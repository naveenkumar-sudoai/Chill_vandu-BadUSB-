/*
 * DISPOSABLE BENCH TEST IMAGE — NOT THE PRODUCTION FIRMWARE.
 *
 * When plugged into an authorized Fedora GNOME desktop this image:
 *   1. waits for the HID keyboard to enumerate,
 *   2. opens https://navelect.cv/ through GNOME's Alt+F2 dialog,
 *   3. waits 2 s,
 *   4. slowly scrolls down using Down-arrow keys.
 *
 * It is keyboard-only: no mouse interface, no pointer movement, no click and
 * no Escape key.  The production firmware remains Safe Idle on cold boot.
 */

#include <stdbool.h>
#include <stdint.h>

#include "class/hid/hid.h"
#include "pico/stdlib.h"
#include "pico/time.h"
#include "tusb.h"

#include "board/board.h"
#include "modes/hid_player.h"
#include "usb/hid_keyboard.h"

#define AUTOPLAY_MOUNT_SETTLE_MS 2000u
#define AUTOPLAY_KEY_DELAY_MS 15u
#define AUTOPLAY_SCROLL_WAIT_MS 100u

static const char s_browser_command[] =
    "xdg-open https://navelect.cv/";

static const hid_step_t s_open_steps[] = {
    // GNOME "Run a Command" dialog (Alt+F2).
    {
        .type = HID_STEP_KEY,
        .modifier = KEYBOARD_MODIFIER_LEFTALT,
        .keycode = HID_KEY_F2,
    },
    {
        .type = HID_STEP_WAIT,
        .wait_ms = 1000,
    },
    {
        .type = HID_STEP_TEXT,
        .text = s_browser_command,
    },
    {
        .type = HID_STEP_KEY,
        .keycode = HID_KEY_ENTER,
    },
    // Give the browser time to open and load the page.
    {
        .type = HID_STEP_WAIT,
        .wait_ms = 2000,
    },
};

static const hid_step_t s_scroll_steps[] = {
    {
        .type = HID_STEP_KEY,
        .keycode = HID_KEY_ARROW_DOWN,
    },
    {
        .type = HID_STEP_WAIT,
        .wait_ms = AUTOPLAY_SCROLL_WAIT_MS,
    },
};

typedef enum {
    TEST_WAIT_USB = 0,
    TEST_OPENING,
    TEST_SCROLLING,
    TEST_FAILED,
} test_phase_t;

static void set_led(uint gpio, bool on) {
    // Status LEDs are active-low.
    gpio_put(gpio, on ? 0 : 1);
}

static void all_leds_off(void) {
    set_led(BOARD_LED_RED_GPIO, false);
    set_led(BOARD_LED_BLUE_GPIO, false);
    set_led(BOARD_LED_GREEN_GPIO, false);
}

int main(void) {
    chill_board_init();
    all_leds_off();
    hid_keyboard_init();

    const tusb_rhport_init_t rh_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL,
    };
    if (!tusb_init(0, &rh_init)) {
        while (true) {
            tight_loop_contents();
        }
    }

    hid_player_t player;
    test_phase_t phase = TEST_WAIT_USB;
    bool mounted = false;
    uint32_t phase_ms = 0;

    for (;;) {
        tud_task();
        const uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        switch (phase) {
            case TEST_WAIT_USB:
                if (tud_mounted() && tud_hid_ready()) {
                    if (!mounted) {
                        mounted = true;
                        phase_ms = now_ms;
                        set_led(BOARD_LED_GREEN_GPIO, true);
                    } else if ((now_ms - phase_ms) >=
                               AUTOPLAY_MOUNT_SETTLE_MS) {
                        set_led(BOARD_LED_GREEN_GPIO, false);
                        set_led(BOARD_LED_RED_GPIO, true);
                        hid_player_start(&player, s_open_steps,
                                         sizeof(s_open_steps) /
                                             sizeof(s_open_steps[0]),
                                         AUTOPLAY_KEY_DELAY_MS);
                        phase = TEST_OPENING;
                    }
                } else if (mounted) {
                    mounted = false;
                    set_led(BOARD_LED_GREEN_GPIO, false);
                }
                break;

            case TEST_OPENING:
                if (hid_player_task(&player, now_ms)) {
                    set_led(BOARD_LED_RED_GPIO, false);
                    if (player.failed) {
                        set_led(BOARD_LED_RED_GPIO, true);
                        phase = TEST_FAILED;
                    } else {
                        set_led(BOARD_LED_BLUE_GPIO, true);
                        hid_player_start(&player, s_scroll_steps,
                                         sizeof(s_scroll_steps) /
                                             sizeof(s_scroll_steps[0]),
                                         AUTOPLAY_KEY_DELAY_MS);
                        phase = TEST_SCROLLING;
                    }
                }
                break;

            case TEST_SCROLLING:
                if (hid_player_task(&player, now_ms)) {
                    // Keep sending slow Down-arrow steps forever.
                    hid_player_start(&player, s_scroll_steps,
                                     sizeof(s_scroll_steps) /
                                         sizeof(s_scroll_steps[0]),
                                     AUTOPLAY_KEY_DELAY_MS);
                }
                break;

            case TEST_FAILED:
                break;
        }

        tight_loop_contents();
    }
}
