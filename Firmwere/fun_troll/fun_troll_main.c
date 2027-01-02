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
 * GPIO20 / SW2 arms/stops the random prank.  Red = ready, green = active.
 * GPIO19 / SW4 schedules the one-shot Notepad message 10 seconds later.
 *
 * The random prank continuously schedules overlapping 15-second effects:
 *   - gibberish typing
 *   - repeated Alt+F4
 *   - mouse jiggle/clicks
 * Sometimes all three start together.  It also occasionally shows the fake
 * Windows Update message, plays beeps, or sends Win+PrtScn.
 *
 * It cannot block the human's keyboard/mouse or detect which app is open.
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
    TROLL_SCRIPT_NONE = 0,
    TROLL_SCRIPT_POPUP,
    TROLL_SCRIPT_SOUND,
    TROLL_SCRIPT_SCREENSHOT,
    TROLL_SCRIPT_NOTEPAD,
} troll_script_t;

typedef struct {
    uint gpio;
    bool raw;
    bool stable;
    uint32_t changed_ms;
} button_state_t;

static hid_player_t s_player;
static troll_script_t s_script = TROLL_SCRIPT_NONE;
static troll_state_t s_state = TROLL_STATE_WAIT_USB;

static button_state_t s_button20 = {.gpio = BOARD_SW_MODE1_GPIO};
static button_state_t s_button19 = {.gpio = BOARD_SW_MODE2_GPIO};

static uint32_t s_rng_state;

static uint32_t s_arm_start_ms;
static uint32_t s_run_start_ms;
static uint32_t s_next_scheduler_ms;

static uint32_t s_type_until_ms;
static uint32_t s_type_next_ms;
static uint32_t s_altf4_until_ms;
static uint32_t s_altf4_next_ms;
static uint32_t s_mouse_until_ms;
static uint32_t s_mouse_next_ms;
static bool s_mouse_running;
static bool s_mouse_click_pending;

static bool s_key_down;
static uint32_t s_key_release_ms;

static bool s_notepad_pending;
static uint32_t s_notepad_start_ms;

static hid_step_t s_notepad_steps[6u + 2u * TROLL_NOTEPAD_ZOOM_STEPS];
static size_t s_notepad_step_count;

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

static bool troll_time_reached(uint32_t now_ms, uint32_t deadline_ms) {
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static bool button_press_event(button_state_t *button, uint32_t now_ms) {
    const bool raw = board_button_raw(button->gpio);
    if (raw != button->raw) {
        button->raw = raw;
        button->changed_ms = now_ms;
        return false;
    }
    if ((now_ms - button->changed_ms) < TROLL_BUTTON_DEBOUNCE_MS) {
        return false;
    }
    if (raw && !button->stable) {
        button->stable = true;
        return true;
    }
    if (!raw) {
        button->stable = false;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Static HID scripts (fake update, sound, screenshot, Notepad)
// ---------------------------------------------------------------------------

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

static const hid_step_t s_screenshot_steps[] = {
    {.type = HID_STEP_KEY,
     .modifier = KEYBOARD_MODIFIER_LEFTGUI,
     .keycode = HID_KEY_PRINT_SCREEN},
};

static const char s_notepad_message[] =
    "hey kid how are u doing look behind you kiddo";

static void build_notepad_steps(void) {
    size_t n = 0;

    s_notepad_steps[n++] = (hid_step_t){
        .type = HID_STEP_KEY,
        .modifier = KEYBOARD_MODIFIER_LEFTGUI,
        .keycode = HID_KEY_R};
    s_notepad_steps[n++] =
        (hid_step_t){.type = HID_STEP_WAIT, .wait_ms = 800};
    s_notepad_steps[n++] =
        (hid_step_t){.type = HID_STEP_TEXT, .text = "notepad"};
    s_notepad_steps[n++] =
        (hid_step_t){.type = HID_STEP_KEY, .keycode = HID_KEY_ENTER};
    s_notepad_steps[n++] =
        (hid_step_t){.type = HID_STEP_WAIT, .wait_ms = 1800};
    s_notepad_steps[n++] =
        (hid_step_t){.type = HID_STEP_TEXT, .text = s_notepad_message};

    // Notepad zoom-in: Ctrl+Plus (Ctrl+Shift+=).
    for (uint32_t i = 0; i < TROLL_NOTEPAD_ZOOM_STEPS; ++i) {
        s_notepad_steps[n++] = (hid_step_t){
            .type = HID_STEP_KEY,
            .modifier =
                KEYBOARD_MODIFIER_LEFTCTRL | KEYBOARD_MODIFIER_LEFTSHIFT,
            .keycode = HID_KEY_EQUAL};
        s_notepad_steps[n++] =
            (hid_step_t){.type = HID_STEP_WAIT, .wait_ms = 250};
    }

    s_notepad_step_count = n;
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

static void mouse_task(uint32_t now_ms) {
    if (!s_mouse_running) {
        return;
    }
    if (!troll_time_reached(now_ms, s_mouse_until_ms)) {
        mouse_stop();
        s_mouse_running = false;
        s_mouse_until_ms = 0;
        return;
    }
    if (!troll_time_reached(now_ms, s_mouse_next_ms)) {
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
// Script and direct-effect control
// ---------------------------------------------------------------------------

static bool start_script(troll_script_t kind, const hid_step_t *steps,
                         size_t count, uint16_t key_delay_ms) {
    if (kind == TROLL_SCRIPT_NONE || s_script != TROLL_SCRIPT_NONE) {
        return false;
    }
    if (s_key_down) {
        if (!hid_keyboard_release()) {
            return false;
        }
        s_key_down = false;
    }
    hid_player_start(&s_player, steps, count, key_delay_ms);
    s_script = kind;
    return true;
}

static void stop_random_effects(void) {
    s_type_until_ms = 0;
    s_altf4_until_ms = 0;
    s_mouse_until_ms = 0;
    if (s_key_down) {
        (void)hid_keyboard_release();
        s_key_down = false;
    }
    if (s_mouse_running) {
        mouse_stop();
        s_mouse_running = false;
    }
}

static void stop_all_actions(void) {
    if (s_script != TROLL_SCRIPT_NONE) {
        hid_player_abort(&s_player);
        s_script = TROLL_SCRIPT_NONE;
    }
    stop_random_effects();
    s_notepad_pending = false;
}

static void start_random_static(uint32_t now_ms) {
    (void)now_ms;
    if (s_script != TROLL_SCRIPT_NONE) {
        return;
    }
    const uint32_t pick = rng_next() % 3u;
    if (pick == 0u) {
        (void)start_script(TROLL_SCRIPT_POPUP, s_popup_steps,
                           sizeof(s_popup_steps) / sizeof(s_popup_steps[0]),
                           12u);
    } else if (pick == 1u) {
        (void)start_script(TROLL_SCRIPT_SOUND, s_sound_steps,
                           sizeof(s_sound_steps) / sizeof(s_sound_steps[0]),
                           12u);
    } else {
        (void)start_script(TROLL_SCRIPT_SCREENSHOT, s_screenshot_steps,
                           sizeof(s_screenshot_steps) /
                               sizeof(s_screenshot_steps[0]),
                           10u);
    }
}

static void start_effect_subset(uint32_t now_ms) {
    uint32_t mask;
    if ((rng_next() % 4u) == 0u) {
        mask = 7u;
    } else {
        mask = rng_between(1u, 7u);
    }

    const uint32_t until_ms = now_ms + TROLL_EFFECT_DURATION_MS;
    if (mask & 1u) {
        s_type_until_ms = until_ms;
    }
    if (mask & 2u) {
        s_mouse_until_ms = until_ms;
        s_mouse_running = true;
        s_mouse_next_ms = now_ms;
    }
    if (mask & 4u) {
        s_altf4_until_ms = until_ms;
    }
}

static void direct_keyboard_task(uint32_t now_ms) {
    if (s_script != TROLL_SCRIPT_NONE) {
        return;
    }

    if (s_key_down) {
        if (troll_time_reached(now_ms, s_key_release_ms) &&
            hid_keyboard_release()) {
            s_key_down = false;
        }
        return;
    }

    if (troll_time_reached(now_ms, s_altf4_until_ms) == false &&
        troll_time_reached(now_ms, s_altf4_next_ms)) {
        if (hid_keyboard_send(KEYBOARD_MODIFIER_LEFTALT, HID_KEY_F4)) {
            s_key_down = true;
            s_key_release_ms = now_ms + 20u;
            s_altf4_next_ms = now_ms + TROLL_ALTF4_INTERVAL_MS;
        }
        return;
    }

    if (troll_time_reached(now_ms, s_type_until_ms) == false &&
        troll_time_reached(now_ms, s_type_next_ms)) {
        static const char charset[] =
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "0123456789!@#$%^&*()-_=+[]{};:,.<>/?|";
        const char c = charset[rng_next() % (sizeof(charset) - 1u)];
        uint8_t modifier = 0;
        uint8_t keycode = 0;
        if (hid_keyboard_ascii_to_key(c, &modifier, &keycode) &&
            hid_keyboard_send(modifier, keycode)) {
            s_key_down = true;
            s_key_release_ms = now_ms + 8u;
            s_type_next_ms = now_ms + TROLL_TYPING_KEY_DELAY_MS;
        }
    }
}

static void script_task(uint32_t now_ms) {
    if (s_script == TROLL_SCRIPT_NONE) {
        return;
    }
    if (hid_player_task(&s_player, now_ms)) {
        const bool was_notepad = (s_script == TROLL_SCRIPT_NOTEPAD);
        s_script = TROLL_SCRIPT_NONE;
        if (was_notepad) {
            s_next_scheduler_ms = now_ms + TROLL_ACTION_INTERVAL_MS;
        }
    }
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main(void) {
    chill_board_init();
    all_leds_off();
    hid_keyboard_init();
    build_notepad_steps();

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

    uint32_t now_ms = 0;

    for (;;) {
        tud_task();
        now_ms = to_ms_since_boot(get_absolute_time());

        const bool usb_ready = tud_mounted() && tud_hid_ready();
        if (!usb_ready) {
            if (s_state != TROLL_STATE_WAIT_USB) {
                stop_all_actions();
                s_state = TROLL_STATE_WAIT_USB;
                all_leds_off();
            }
            tight_loop_contents();
            continue;
        }

        if (s_state == TROLL_STATE_WAIT_USB) {
            s_state = TROLL_STATE_READY;
            leds_ready();
        }

        if (button_press_event(&s_button20, now_ms)) {
            if (s_state == TROLL_STATE_READY) {
                s_state = TROLL_STATE_ARMING;
                s_arm_start_ms = now_ms;
                s_script = TROLL_SCRIPT_NONE;
                leds_active();
            } else if (s_state == TROLL_STATE_ARMING ||
                       s_state == TROLL_STATE_RUNNING) {
                stop_all_actions();
                s_state = TROLL_STATE_READY;
                leds_ready();
            }
        }

        if (button_press_event(&s_button19, now_ms) &&
            !s_notepad_pending && s_script != TROLL_SCRIPT_NOTEPAD) {
            s_notepad_pending = true;
            s_notepad_start_ms = now_ms + TROLL_NOTEPAD_DELAY_MS;
        }

        if (s_notepad_pending &&
            troll_time_reached(now_ms, s_notepad_start_ms) &&
            s_script == TROLL_SCRIPT_NONE) {
            s_notepad_pending = false;
            stop_random_effects();
            if (!start_script(TROLL_SCRIPT_NOTEPAD, s_notepad_steps,
                              s_notepad_step_count,
                              TROLL_NOTEPAD_KEY_DELAY_MS)) {
                s_notepad_pending = true;
                s_notepad_start_ms = now_ms + 500u;
            }
        }

        if (s_state == TROLL_STATE_ARMING) {
            if ((now_ms - s_arm_start_ms) >= TROLL_ARM_DELAY_MS) {
                s_state = TROLL_STATE_RUNNING;
                s_run_start_ms = now_ms;
                s_next_scheduler_ms = now_ms;
            }
        } else if (s_state == TROLL_STATE_RUNNING) {
            const bool timed_out =
                (TROLL_RUN_LIMIT_MS > 0u) &&
                ((now_ms - s_run_start_ms) >= TROLL_RUN_LIMIT_MS);
            if (timed_out) {
                stop_all_actions();
                s_state = TROLL_STATE_READY;
                leds_ready();
            } else {
                script_task(now_ms);
                mouse_task(now_ms);
                direct_keyboard_task(now_ms);

                if (s_script == TROLL_SCRIPT_NONE &&
                    !s_notepad_pending &&
                    troll_time_reached(now_ms, s_next_scheduler_ms)) {
                    s_next_scheduler_ms =
                        now_ms + TROLL_ACTION_INTERVAL_MS +
                        rng_between(0u, TROLL_ACTION_JITTER_MS);
                    if ((rng_next() % 100u) < 80u) {
                        start_effect_subset(now_ms);
                    } else {
                        start_random_static(now_ms);
                    }
                }
            }
        } else if (s_state == TROLL_STATE_READY) {
            script_task(now_ms);
        }

        tight_loop_contents();
    }
}
