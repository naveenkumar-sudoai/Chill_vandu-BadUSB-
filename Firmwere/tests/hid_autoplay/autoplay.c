/*
 * DISPOSABLE BENCH TEST IMAGE — NOT THE PRODUCTION FIRMWARE.
 *
 * When plugged into an authorized Fedora GNOME desktop this image:
 *   1. waits for the HID keyboard to enumerate,
 *   2. opens the default terminal (ptyxis) through GNOME's Alt+F2 dialog,
 *   3. runs mpv on the configured YouTube Shorts URL.
 *
 * It auto-types on every USB enumeration.  The production firmware remains
 * Safe Idle on cold boot and never does this.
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

static const char s_media_command[] =
    "mpv --no-resume-playback "
    "https://www.youtube.com/shorts/HPjGaGlF5XY";

static const hid_step_t s_steps[] = {
    // Ensure no GNOME overview/dialog intercepts the launcher.
    {
        .type = HID_STEP_KEY,
        .keycode = HID_KEY_ESCAPE,
    },
    {
        .type = HID_STEP_WAIT,
        .wait_ms = 300,
    },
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
        .text = "ptyxis",
    },
    {
        .type = HID_STEP_KEY,
        .keycode = HID_KEY_ENTER,
    },
    {
        .type = HID_STEP_WAIT,
        .wait_ms = 3500,
    },
    // Terminal is open and focused: start mpv with the Shorts URL.
    {
        .type = HID_STEP_TEXT,
        .text = s_media_command,
    },
    {
        .type = HID_STEP_KEY,
        .keycode = HID_KEY_ENTER,
    },
    {
        .type = HID_STEP_WAIT,
        .wait_ms = 1500,
    },
};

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
    bool mounted = false;
    bool started = false;
    bool done = false;
    uint32_t mounted_ms = 0;

    for (;;) {
        tud_task();
        const uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        if (!started) {
            if (tud_mounted() && tud_hid_ready()) {
                if (!mounted) {
                    mounted = true;
                    mounted_ms = now_ms;
                    set_led(BOARD_LED_GREEN_GPIO, true);
                } else if ((now_ms - mounted_ms) >= AUTOPLAY_MOUNT_SETTLE_MS) {
                    set_led(BOARD_LED_GREEN_GPIO, false);
                    set_led(BOARD_LED_RED_GPIO, true);
                    hid_player_start(&player, s_steps,
                                     sizeof(s_steps) / sizeof(s_steps[0]),
                                     AUTOPLAY_KEY_DELAY_MS);
                    started = true;
                }
            } else if (mounted) {
                mounted = false;
                set_led(BOARD_LED_GREEN_GPIO, false);
            }
        } else if (!done) {
            if (hid_player_task(&player, now_ms)) {
                done = true;
                // Red means the sequence failed; blue means it completed.
                set_led(BOARD_LED_RED_GPIO, player.failed);
                set_led(BOARD_LED_BLUE_GPIO, !player.failed);
            }
        }

        tight_loop_contents();
    }
}
