#include "ui/ui.h"

#include "config/config.h"
#include "logging/logging.h"
#include "modes/mode1_action/mode1_action.h"
#include "modes/mode2_action/mode2_action.h"
#include "modes/mode3_editor/mode3_editor.h"
#include "pico/time.h"
#include "storage/storage.h"
#include "ui/button.h"
#include "ui/led.h"
#include "usb/hid_keyboard.h"

static ui_state_t s_state;
static button_id_t s_selected;
static uint32_t s_select_deadline_ms;
static uint8_t s_alert_code;
static uint32_t s_alert_until_ms;

static bool reached(uint32_t now_ms, uint32_t deadline_ms) {
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static led_color_t color_for_mode(button_id_t mode) {
    switch (mode) {
        case BUTTON_MODE1:
            return LED_RED;
        case BUTTON_MODE2:
            return LED_BLUE;
        case BUTTON_MODE3:
            return LED_GREEN;
        default:
            return LED_RED;
    }
}

const char *ui_state_name(ui_state_t state) {
    switch (state) {
        case UI_SAFE_IDLE:
            return "SAFE_IDLE";
        case UI_MODE_SELECTED:
            return "MODE_SELECTED";
        case UI_EXECUTING:
            return "EXECUTING";
        case UI_EDITOR:
            return "EDITOR";
    }
    return "?";
}

ui_state_t ui_state(void) {
    return s_state;
}

bool ui_cli_allowed(void) {
    return s_state == UI_SAFE_IDLE || s_state == UI_EDITOR;
}

void ui_reload_config(void) {
    config_status_reset();
    if (storage_fs_ready()) {
        if (!config_seed_missing()) {
            logging_log('W', "Could not create missing default files on storage");
        }
        (void)config_load_all();
    } else {
        (void)config_load_all();  // marks files missing, keeps defaults
    }

    if (config_has_issue()) {
        logging_log('W', "Configuration warning: safe defaults/fallback active");
    }
}

static void set_alert(uint8_t code, uint32_t duration_ms, uint32_t now_ms) {
    s_alert_code = code;
    s_alert_until_ms = now_ms + duration_ms;
}

static void enter_safe_idle(void) {
    s_state = UI_SAFE_IDLE;
    s_selected = BUTTON_COUNT;
    // Harmless if the HID endpoint is not ready (for example during the
    // editor's USB re-enumeration).
    (void)hid_keyboard_release();
}

static void cancel_active_and_idle(void) {
    if (s_state == UI_EXECUTING) {
        if (s_selected == BUTTON_MODE1) {
            mode1_cancel();
        } else if (s_selected == BUTTON_MODE2) {
            mode2_cancel();
        }
    } else if (s_state == UI_EDITOR) {
        mode3_exit();
    }
    enter_safe_idle();
}

static bool arm_selected_mode(uint32_t now_ms) {
    bool started = false;
    switch (s_selected) {
        case BUTTON_MODE1:
            started = mode1_start();
            break;
        case BUTTON_MODE2:
            started = mode2_start();
            break;
        case BUTTON_MODE3:
            started = mode3_enter();
            break;
        default:
            break;
    }

    if (!started) {
        logging_log('W', "Mode %u could not be armed",
                    (unsigned)(s_selected + 1));
        set_alert(LED_ERROR_ACTION, 2500u, now_ms);
        enter_safe_idle();
        return false;
    }

    s_state = (s_selected == BUTTON_MODE3) ? UI_EDITOR : UI_EXECUTING;
    logging_log('I', "Mode %u armed", (unsigned)(s_selected + 1));
    return true;
}

bool ui_auto_start_mode2(uint32_t now_ms) {
    if (s_state != UI_SAFE_IDLE) {
        return false;
    }
    if (!g_config.mode2.enabled ||
        g_config.mode2.action != MODE2_ACTION_BROWSER_TYPE) {
        return false;
    }

    s_selected = BUTTON_MODE2;
    s_select_deadline_ms = 0;
    if (!mode2_start()) {
        logging_log('W', "Mode 2 auto-start failed");
        set_alert(LED_ERROR_ACTION, 2500u, now_ms);
        enter_safe_idle();
        return false;
    }

    s_state = UI_EXECUTING;
    logging_log('I', "Mode 2 auto-started: browser_type");
    return true;
}

static void handle_button_event(button_id_t id, button_event_t event,
                                uint32_t now_ms) {
    switch (s_state) {
        case UI_SAFE_IDLE:
            if (event == BUTTON_EVENT_SHORT) {
                s_selected = id;
                s_select_deadline_ms =
                    now_ms + g_config.system.select_timeout_ms;
                s_state = UI_MODE_SELECTED;
                logging_log('I', "Mode %u selected (hold to arm)",
                            (unsigned)(id + 1));
            }
            break;

        case UI_MODE_SELECTED:
            if (id == s_selected && event == BUTTON_EVENT_LONG) {
                (void)arm_selected_mode(now_ms);
            } else if (id != s_selected && event == BUTTON_EVENT_SHORT) {
                logging_log('I', "Selection cancelled");
                enter_safe_idle();
            }
            break;

        case UI_EXECUTING:
            if (event == BUTTON_EVENT_SHORT) {
                logging_log('I', "Action cancelled by button");
                cancel_active_and_idle();
            }
            break;

        case UI_EDITOR:
            if (event == BUTTON_EVENT_SHORT) {
                logging_log('I', "Editor exit requested");
                cancel_active_and_idle();
            }
            break;
    }
}

static void service_selection_timeout(uint32_t now_ms) {
    if (s_state == UI_MODE_SELECTED &&
        reached(now_ms, s_select_deadline_ms)) {
        logging_log('I', "Selection timed out; Safe Idle");
        enter_safe_idle();
    }
}

static void service_active_mode(uint32_t now_ms) {
    if (s_state == UI_EXECUTING) {
        action_result_t result = ACTION_RESULT_RUNNING;
        if (s_selected == BUTTON_MODE1) {
            result = mode1_task(now_ms);
        } else if (s_selected == BUTTON_MODE2) {
            result = mode2_task(now_ms);
        }

        if (result != ACTION_RESULT_RUNNING) {
            if (result == ACTION_RESULT_FAILED) {
                set_alert(LED_ERROR_ACTION, 2500u, now_ms);
            }
            enter_safe_idle();
        }
    } else if (s_state == UI_EDITOR) {
        mode3_task(now_ms);
    }
}

static uint8_t persistent_error_code(void) {
    if (!storage_fs_ready()) {
        return LED_ERROR_NO_STORAGE;
    }
    if (storage_using_fallback()) {
        return LED_ERROR_SD_FALLBACK;
    }
    if (config_has_issue()) {
        return LED_ERROR_CONFIG;
    }
    return LED_ERROR_NONE;
}

static void refresh_led(uint32_t now_ms) {
    if (s_alert_code != LED_ERROR_NONE &&
        reached(now_ms, s_alert_until_ms)) {
        s_alert_code = LED_ERROR_NONE;
    }

    if (s_state == UI_SAFE_IDLE) {
        if (s_alert_code != LED_ERROR_NONE) {
            led_set_error(s_alert_code);
            return;
        }
        const uint8_t code = persistent_error_code();
        if (code != LED_ERROR_NONE) {
            led_set_error(code);
        } else {
            led_set_off();
        }
        return;
    }

    if (s_state == UI_MODE_SELECTED || s_state == UI_EXECUTING) {
        led_set_solid(color_for_mode(s_selected));
    } else if (s_state == UI_EDITOR) {
        led_set_solid(LED_GREEN);
    }
}

void ui_init(void) {
    s_state = UI_SAFE_IDLE;
    s_selected = BUTTON_COUNT;
    s_select_deadline_ms = 0;
    s_alert_code = LED_ERROR_NONE;
    s_alert_until_ms = 0;

    button_init();
    led_init();
    ui_reload_config();
    // storage_init() leaves a mount event for the first main-loop service;
    // the config was just loaded above, so consume it here.
    (void)storage_take_mount_event();

    const uint32_t now_ms = to_ms_since_boot(get_absolute_time());
    refresh_led(now_ms);
    logging_log('I', "Cold boot: Safe Idle");
}

void ui_task(uint32_t now_ms) {
    button_task(now_ms);

    // A card/mount transition only matters while no action owns storage.
    if (s_state == UI_SAFE_IDLE || s_state == UI_MODE_SELECTED) {
        if (storage_take_mount_event()) {
            ui_reload_config();
        }
    }

    button_id_t id = BUTTON_COUNT;
    button_event_t event = BUTTON_EVENT_NONE;
    while (button_take_event(&id, &event)) {
        handle_button_event(id, event, now_ms);
    }

    service_selection_timeout(now_ms);
    service_active_mode(now_ms);
    refresh_led(now_ms);
}
