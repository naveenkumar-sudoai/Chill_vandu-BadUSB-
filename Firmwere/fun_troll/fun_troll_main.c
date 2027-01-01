/*
 * FUN_troll — separate, disposable HID prank bench image for the
 * Chill Vandu Rev 2.0 board.
 *
 * This firmware is intentionally HID-only:
 *   - no SD card
 *   - no production config files
 *   - no MSC/config drive
 *   - no network
 *
 * GPIO20 / SW2 arms and stops the demo.  Red = ready, green = active.
 *
 * It can close the focused window (Alt+F4), inject random typing and mouse
 * movement, take a screenshot, play beeps, and show a fake Windows Update
 * message box.  It cannot block the user's physical keyboard/mouse, detect
 * which application is open, or run truly hidden.
 *
 * The main production firmware is untouched.
 */

#include <stdbool.h>
#include <stdint.h>

#include "class/hid/hid.h"
#include "pico/stdlib.h"
#include "pico/time.h"
#include "tusb.h"

#include "board/board.h"
#include "modes/hid_player.h"
#include "troll_config.h"
#include "usb/hid_keyboard.h"

#define TROLL_BUTTON_DEBOUNCE_MS 25u

typedef enum {
    TROLL_STATE_WAIT_USB = 0,
    TROLL_STATE_READY,
    TROLL_STATE_ARMING,
    TROLL_STATE_RUNNING,
} troll_state_t;

typedef enum {
    TROLL_ACTION_NONE = 0,
    TROLL_ACTION_PLAYER,
    TROLL_ACTION_MOUSE,
} troll_action_t;

static hid_player_t s_player;
static troll_action_t s_action = TROLL_ACTION_NONE;
static uint32_t s_next_action_ms;
static uint32_t s_arm_start_ms;
static uint32_t s_run_start_ms;
static uint32_t s_mouse_end_ms;
static uint32_t s_mouse_next_ms;
static bool s_mouse_click_pending;
static uint32_t s_rng_state;

static bool s_button_raw;
static bool s_button_stable;
static uint32_t s_button_changed_ms;

static char s_type_text[TROLL_TYPING_MAX_CHARS + 1u];
static hid_step_t s_type_steps[1];

static void set_led(uint gpio, bool on) {
    // Status LEDs are active-low.
    gpio_put(gpio, on ? 0 : 1);
}

static void all_leds_off(void) {
    set_led(BOARD_LED_RED_GPIO, false);
    set_led(BOARD_LED_BLUE_GPIO, false);
    set_led(BOARD_LED_GREEN_GPIO, false);
}

static void leds_ready(void) {
    set_led(BOARD_LED_RED_GPIO, true);
    set_led(BOARD_LED_BLUE_GPIO, false);
    set_led(BOARD_LED_GREEN_GPIO, false);
}

static void leds_active(void) {
    set_led(BOARD_LED_RED_GPIO, false);
    set_led(BOARD_LED_BLUE_GPIO, false);
    set_led(BOARD_LED_GREEN_GPIO, true);
}

static uint32_t rng_next(void) {
    uint32_t x = s_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng_state = x;
    return x;
}

static uint32_t rng_between(uint32_t lo, uint32_t hi) {
    if (hi <= lo) {
        return lo;
    }
    return lo + (rng_next() % (hi - lo + 1u));
}

static bool button_press_event(uint32_t now_ms) {
    const bool raw = board_button_raw(TROLL_BUTTON_GPIO);
    if (raw != s_button_raw) {
        s_button_raw = raw;
        s_button_changed_ms = now_ms;
        return false;
    }
    if ((now_ms - s_button_changed_ms) < TROLL_BUTTON_DEBOUNCE_MS) {
        return false;
    }
    if (raw && !s_button_stable) {
        s_button_stable = true;
        return true;
    }
    if (!raw) {
        s_button_stable = false;
    }
    return false;
}

// ---------------------------------------------------------------------------
// HID action scripts
// ---------------------------------------------------------------------------

static const hid_step_t s_close_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTALT,
     .keycode = HID_KEY_F4},
};

static const hid_step_t s_screenshot_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTGUI,
     .keycode = HID_KEY_PRINT_SCREEN},
};

#if TROLL_ENABLE_LOCK
static const hid_step_t s_lock_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTGUI,
     .keycode = HID_KEY_L},
};
#endif

static const char s_sound_cmd[] =
    "powershell -NoProfile -WindowStyle Hidden -Command "
    "\"[console]::beep(1200,180);[console]::beep(500,250)\"";

static const hid_step_t s_sound_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTGUI,
     .keycode = HID_KEY_R},
    {.type = HID_STEP_WAIT, .wait_ms = 700},
    {.type = HID_STEP_TEXT, .text = s_sound_cmd},
    {.type = HID_STEP_KEY, .keycode = HID_KEY_ENTER},
    {.type = HID_STEP_WAIT, .wait_ms = 500},
};

static const char s_popup_cmd[] =
    "powershell -NoProfile -WindowStyle Hidden -Command "
    "\"Add-Type -AssemblyName PresentationFramework; "
    "[System.Windows.MessageBox]::Show('Windows Update is installing. "
    "Please do not turn off your computer.','Windows Update')\"";

static const hid_step_t s_popup_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTGUI,
     .keycode = HID_KEY_R},
    {.type = HID_STEP_WAIT, .wait_ms = 700},
    {.type = HID_STEP_TEXT, .text = s_popup_cmd},
    {.type = HID_STEP_KEY, .keycode = HID_KEY_ENTER},
    {.type = HID_STEP_WAIT, .wait_ms = 1000},
};

static void start_player(const hid_step_t *steps, size_t count,
                         uint16_t key_delay_ms) {
    hid_player_start(&s_player, steps, count, key_delay_ms);
    s_action = TROLL_ACTION_PLAYER;
}

static void start_random_typing(void) {
    static const char charset[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789!@#$%^&*()-_=+[]{};:,.<>/?|";
    const uint32_t len =
        rng_between(7u, TROLL_TYPING_MAX_CHARS);
    for (uint32_t i = 0; i < len; ++i) {
        s_type_text[i] = charset[rng_next() % (sizeof(charset) - 1u)];
    }
    s_type_text[len] = '\0';
    s_type_steps[0] = (hid_step_t){.type = HID_STEP_TEXT,
                                    .text = s_type_text};
    start_player(s_type_steps, 1,
                 (uint16_t)TROLL_TYPING_KEY_DELAY_MS);
}

// ---------------------------------------------------------------------------
// HID mouse
// ---------------------------------------------------------------------------

static bool mouse_send(const hid_mouse_report_t *report) {
    if (!tud_hid_n_ready(1u)) {
        return false;
    }
    return tud_hid_n_report(1u, 0, report, sizeof(*report));
}

static void mouse_stop(void) {
    const hid_mouse_report_t zero = {0};
    (void)mouse_send(&zero);
}

static void mouse_start(uint32_t now_ms) {
    s_action = TROLL_ACTION_MOUSE;
    s_mouse_end_ms = now_ms + TROLL_MOUSE_DURATION_MS;
    s_mouse_next_ms = now_ms;
    s_mouse_click_pending = false;
}

static void mouse_task(uint32_t now_ms) {
    if ((int32_t)(now_ms - s_mouse_next_ms) < 0) {
        return;
    }
    s_mouse_next_ms = now_ms + TROLL_MOUSE_STEP_MS;

    hid_mouse_report_t report = {0};
    report.x = (int8_t)((int32_t)rng_between(0u, 60u) - 30);
    report.y = (int8_t)((int32_t)rng_between(0u, 60u) - 30);

    if (s_mouse_click_pending) {
        report.buttons = 1u;
        s_mouse_click_pending = false;
    } else if ((rng_next() % 20u) == 0u) {
        s_mouse_click_pending = true;
    }
    (void)mouse_send(&report);
}

// ---------------------------------------------------------------------------
// Action scheduler
// ---------------------------------------------------------------------------

static void stop_actions(void) {
    if (s_action == TROLL_ACTION_PLAYER) {
        hid_player_abort(&s_player);
    } else if (s_action == TROLL_ACTION_MOUSE) {
        mouse_stop();
    }
    s_action = TROLL_ACTION_NONE;
}

static void start_random_action(uint32_t now_ms) {
#if TROLL_ENABLE_LOCK
    const uint32_t action_count = 7u;
#else
    const uint32_t action_count = 6u;
#endif
    const uint32_t pick = rng_next() % action_count;

    switch (pick) {
        case 0:
            start_random_typing();
            break;
        case 1:
            mouse_start(now_ms);
            break;
        case 2:
            start_player(s_close_steps,
                         sizeof(s_close_steps) / sizeof(s_close_steps[0]),
                         10u);
            break;
        case 3:
            start_player(s_popup_steps,
                         sizeof(s_popup_steps) / sizeof(s_popup_steps[0]),
                         12u);
            break;
        case 4:
            start_player(s_screenshot_steps,
                         sizeof(s_screenshot_steps) /
                             sizeof(s_screenshot_steps[0]),
                         10u);
            break;
        case 5:
            start_player(s_sound_steps,
                         sizeof(s_sound_steps) / sizeof(s_sound_steps[0]),
                         12u);
            break;
#if TROLL_ENABLE_LOCK
        case 6:
            start_player(s_lock_steps,
                         sizeof(s_lock_steps) / sizeof(s_lock_steps[0]),
                         10u);
            break;
#endif
        default:
            break;
    }
}

static void action_finished(uint32_t now_ms) {
    s_action = TROLL_ACTION_NONE;
    s_next_action_ms =
        now_ms + TROLL_ACTION_INTERVAL_MS +
        rng_between(0u, TROLL_ACTION_JITTER_MS);
}

int main(void) {
    chill_board_init();
    all_leds_off();
    hid_keyboard_init();

    s_rng_state = time_us_32() ^ 0x9E3779B9u;
    if (s_rng_state == 0u) {
        s_rng_state = 0x1u;
    }

    const tusb_rhport_init_t rh_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL,
    };
    if (!tusb_init(0, &rh_init)) {
        while (true) {
            tight_loop_contents();
        }
    }

    troll_state_t state = TROLL_STATE_WAIT_USB;
    uint32_t now_ms = 0;

    for (;;) {
        tud_task();
        now_ms = to_ms_since_boot(get_absolute_time());

        const bool usb_ready = tud_mounted() && tud_hid_ready();
        if (!usb_ready) {
            if (state != TROLL_STATE_WAIT_USB) {
                stop_actions();
                state = TROLL_STATE_WAIT_USB;
                all_leds_off();
            }
            tight_loop_contents();
            continue;
        }

        if (state == TROLL_STATE_WAIT_USB) {
            state = TROLL_STATE_READY;
            leds_ready();
        }

        if (button_press_event(now_ms)) {
            if (state == TROLL_STATE_READY) {
                state = TROLL_STATE_ARMING;
                s_arm_start_ms = now_ms;
                s_action = TROLL_ACTION_NONE;
                leds_active();
            } else if (state == TROLL_STATE_ARMING ||
                       state == TROLL_STATE_RUNNING) {
                stop_actions();
                state = TROLL_STATE_READY;
                leds_ready();
            }
        }

        if (state == TROLL_STATE_ARMING) {
            if ((now_ms - s_arm_start_ms) >= TROLL_ARM_DELAY_MS) {
                state = TROLL_STATE_RUNNING;
                s_run_start_ms = now_ms;
                s_next_action_ms = now_ms;
            }
        } else if (state == TROLL_STATE_RUNNING) {
            const bool timed_out =
                (TROLL_RUN_LIMIT_MS > 0u) &&
                ((now_ms - s_run_start_ms) >= TROLL_RUN_LIMIT_MS);
            if (timed_out) {
                stop_actions();
                state = TROLL_STATE_READY;
                leds_ready();
            } else if (s_action == TROLL_ACTION_PLAYER) {
                if (hid_player_task(&s_player, now_ms)) {
                    action_finished(now_ms);
                }
            } else if (s_action == TROLL_ACTION_MOUSE) {
                if ((int32_t)(now_ms - s_mouse_end_ms) >= 0) {
                    mouse_stop();
                    action_finished(now_ms);
                } else {
                    mouse_task(now_ms);
                }
            } else if ((int32_t)(now_ms - s_next_action_ms) >= 0) {
                start_random_action(now_ms);
            }
        }

        tight_loop_contents();
    }
}
