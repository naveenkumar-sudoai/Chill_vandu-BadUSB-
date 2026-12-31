/*
 * DISPOSABLE BENCH TEST IMAGE — NOT THE PRODUCTION FIRMWARE.
 *
 * When plugged into an authorized Fedora GNOME desktop this image:
 *   1. waits for the HID keyboard to enumerate,
 *   2. opens the URL in the default browser through GNOME's Alt+F2 dialog
 *      using xdg-open,
 *   3. waits 3 s, homes the relative mouse to the top-left corner, moves to
 *      the center of the 1920x1080 desktop, and left-clicks to play.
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
#define AUTOPLAY_BROWSER_SETTLE_MS 3000u

/*
 * Fedora GNOME desktop used for this bench test is 1920x1080.
 * Mouse reports are relative, so the test first slams the pointer into the
 * top-left corner, then walks slowly to (960, 540).  Update these constants
 * if the test desktop resolution changes.
 */
#define AUTOPLAY_SCREEN_WIDTH 1920u
#define AUTOPLAY_SCREEN_HEIGHT 1080u
#define AUTOPLAY_HOME_REPORTS 30u
#define AUTOPLAY_MOUSE_HOME_STEP_MS 1u
#define AUTOPLAY_MOUSE_MOVE_STEP_MS 4u
#define AUTOPLAY_MOUSE_SETTLE_MS 250u
#define AUTOPLAY_CLICK_HOLD_MS 80u

/*
 * 0x01 = left click (play/pause).  A right click would open the browser's
 * context menu instead of starting playback, so playback uses left click.
 */
#define AUTOPLAY_CLICK_BUTTON 0x01u

static const char s_browser_command[] =
    "xdg-open https://www.youtube.com/shorts/HPjGaGlF5XY";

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
        .text = s_browser_command,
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

typedef enum {
    TEST_WAIT_USB = 0,
    TEST_KEYBOARD,
    TEST_BROWSER_WAIT,
    TEST_MOUSE,
    TEST_DONE,
} test_phase_t;

typedef enum {
    MOUSE_HOME = 0,
    MOUSE_HOME_SETTLE,
    MOUSE_CENTER_DIAGONAL,
    MOUSE_CENTER_X,
    MOUSE_CLICK_DOWN,
    MOUSE_CLICK_UP,
    MOUSE_DONE,
} mouse_phase_t;

static void set_led(uint gpio, bool on) {
    // Status LEDs are active-low.
    gpio_put(gpio, on ? 0 : 1);
}

static void all_leds_off(void) {
    set_led(BOARD_LED_RED_GPIO, false);
    set_led(BOARD_LED_BLUE_GPIO, false);
    set_led(BOARD_LED_GREEN_GPIO, false);
}

static bool mouse_send(uint8_t buttons, int8_t dx, int8_t dy) {
    // HID instance 1 is the mouse interface in usb_descriptors.c.
    if (!tud_hid_n_ready(1)) {
        return false;
    }
    return tud_hid_n_mouse_report(1, 0, buttons, dx, dy, 0, 0);
}

static mouse_phase_t s_mouse_phase;
static uint32_t s_mouse_next_ms;
static uint32_t s_mouse_steps;

static void mouse_start(uint32_t now_ms) {
    s_mouse_phase = MOUSE_HOME;
    s_mouse_steps = 0;
    s_mouse_next_ms = now_ms;
}

static bool mouse_task(uint32_t now_ms) {
    if ((int32_t)(now_ms - s_mouse_next_ms) < 0) {
        return false;
    }

    switch (s_mouse_phase) {
        case MOUSE_HOME:
            if (mouse_send(0, -127, -127)) {
                ++s_mouse_steps;
                s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_HOME_STEP_MS;
                if (s_mouse_steps >= AUTOPLAY_HOME_REPORTS) {
                    s_mouse_phase = MOUSE_HOME_SETTLE;
                    s_mouse_steps = 0;
                    s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_SETTLE_MS;
                }
            }
            break;

        case MOUSE_HOME_SETTLE:
            s_mouse_phase = MOUSE_CENTER_DIAGONAL;
            s_mouse_steps = 0;
            s_mouse_next_ms = now_ms;
            break;

        case MOUSE_CENTER_DIAGONAL:
            if (mouse_send(0, 1, 1)) {
                ++s_mouse_steps;
                s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_MOVE_STEP_MS;
                if (s_mouse_steps >= AUTOPLAY_SCREEN_HEIGHT / 2u) {
                    s_mouse_phase = MOUSE_CENTER_X;
                    s_mouse_steps = 0;
                }
            }
            break;

        case MOUSE_CENTER_X:
            if (mouse_send(0, 1, 0)) {
                ++s_mouse_steps;
                s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_MOVE_STEP_MS;
                const uint32_t x_steps =
                    AUTOPLAY_SCREEN_WIDTH / 2u - AUTOPLAY_SCREEN_HEIGHT / 2u;
                if (s_mouse_steps >= x_steps) {
                    s_mouse_phase = MOUSE_CLICK_DOWN;
                    s_mouse_steps = 0;
                    s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_SETTLE_MS;
                }
            }
            break;

        case MOUSE_CLICK_DOWN:
            if (mouse_send(AUTOPLAY_CLICK_BUTTON, 0, 0)) {
                s_mouse_phase = MOUSE_CLICK_UP;
                s_mouse_next_ms = now_ms + AUTOPLAY_CLICK_HOLD_MS;
            }
            break;

        case MOUSE_CLICK_UP:
            if (mouse_send(0, 0, 0)) {
                s_mouse_phase = MOUSE_DONE;
                s_mouse_next_ms = now_ms + AUTOPLAY_MOUSE_SETTLE_MS;
            }
            break;

        case MOUSE_DONE:
            return true;

        default:
            return true;
    }
    return false;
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
    bool failed = false;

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
                        hid_player_start(&player, s_steps,
                                         sizeof(s_steps) / sizeof(s_steps[0]),
                                         AUTOPLAY_KEY_DELAY_MS);
                        phase = TEST_KEYBOARD;
                    }
                } else if (mounted) {
                    mounted = false;
                    set_led(BOARD_LED_GREEN_GPIO, false);
                }
                break;

            case TEST_KEYBOARD:
                if (hid_player_task(&player, now_ms)) {
                    if (player.failed) {
                        failed = true;
                        phase = TEST_DONE;
                    } else {
                        set_led(BOARD_LED_RED_GPIO, false);
                        set_led(BOARD_LED_BLUE_GPIO, true);
                        phase_ms = now_ms;
                        phase = TEST_BROWSER_WAIT;
                    }
                }
                break;

            case TEST_BROWSER_WAIT:
                if ((now_ms - phase_ms) >= AUTOPLAY_BROWSER_SETTLE_MS) {
                    mouse_start(now_ms);
                    phase = TEST_MOUSE;
                }
                break;

            case TEST_MOUSE:
                if (mouse_task(now_ms)) {
                    phase = TEST_DONE;
                }
                break;

            case TEST_DONE:
                if (failed) {
                    set_led(BOARD_LED_RED_GPIO, true);
                    set_led(BOARD_LED_BLUE_GPIO, false);
                } else {
                    set_led(BOARD_LED_RED_GPIO, false);
                    set_led(BOARD_LED_BLUE_GPIO, true);
                }
                break;
        }

        tight_loop_contents();
    }
}
