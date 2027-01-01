/*
 * Minimal browser-only firmware for the Chill Vandu Rev 2.0 board.
 *
 * Button map:
 *   SW2 / GPIO20  - open the configured browser page, type MESSAGE, Enter
 *   SW4 / GPIO19  - copy all PDFs from the host Documents folder to microSD
 *   SW3 / GPIO18  - enter/exit the config drive (Mode 3 editor)
 *
 * It intentionally has no Mode 1, no 3-mode selection state machine and no
 * automatic firing.  USB is initialized before storage so the device
 * enumerates even if the storage path is slow.
 */

#include <stdbool.h>
#include <stdint.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#include "board/board.h"
#include "config/config.h"
#include "logging/logging.h"
#include "modes/mode2_action/mode2_action.h"
#include "modes/mode3_editor/mode3_editor.h"
#include "storage/storage.h"
#include "ui/button.h"
#include "ui/led.h"
#include "ui/ui.h"
#include "usb/cdc_cli.h"
#include "usb/hid_keyboard.h"
#include "usb/usb.h"
#include "usb/usb_cdc.h"
#include "usb/usb_msc.h"

#define WATCHDOG_TIMEOUT_MS 8000u
#define USB_ENUMERATION_WAIT_MS 2000u

int main(void) {
    chill_board_init();
    config_init();
    watchdog_enable(WATCHDOG_TIMEOUT_MS, true);
    watchdog_update();

    logging_init();
    usb_cdc_init();
    usb_msc_init();
    hid_keyboard_init();

    if (!usb_init()) {
        logging_log('E', "USB initialization failed");
        while (true) {
            watchdog_update();
            tight_loop_contents();
        }
    }

    // Let the host enumerate before touching external storage.  The normal
    // production firmware mounts storage first; that path was too fragile on
    // this board.
    const uint32_t wait_start = to_ms_since_boot(get_absolute_time());
    while (!usb_is_mounted() &&
           (to_ms_since_boot(get_absolute_time()) - wait_start) <
               USB_ENUMERATION_WAIT_MS) {
        usb_task();
        watchdog_update();
        sleep_ms(20);
    }

    storage_init();

    // ui_init() initializes the LEDs, the debounced buttons, and loads the
    // config.  Its Safe Idle state machine is not used by this minimal build.
    ui_init();
    led_set_off();

    bool editing = false;
    bool running = false;
    bool copy_running = false;
    bool copy_led_on = false;
    uint32_t copy_led_next_ms = 0;
    button_id_t id = BUTTON_COUNT;
    button_event_t event = BUTTON_EVENT_NONE;

    for (;;) {
        const uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        usb_task();
        storage_task();
        usb_cdc_task();

        button_task(now_ms);
        while (button_take_event(&id, &event)) {
            if (event != BUTTON_EVENT_SHORT) {
                continue;
            }

            if (id == BUTTON_MODE1) {
                // SW2 / GPIO20: ChatGPT/browser typing action.
                if (editing) {
                    continue;
                }
                if (running) {
                    mode2_cancel();
                    running = false;
                    copy_running = false;
                    gpio_put(BOARD_LED_RED_GPIO, 1);
                    led_set_off();
                } else if (g_config.mode2.enabled) {
                    g_config.mode2.action = MODE2_ACTION_BROWSER_TYPE;
                    g_config.mode2.open_browser = true;
                    g_config.mode2.press_enter = true;
                    if (mode2_start()) {
                        running = true;
                        copy_running = false;
                        led_set_solid(LED_BLUE);
                    } else {
                        logging_log('E', "Browser action could not start");
                        led_set_error(LED_ERROR_ACTION);
                    }
                }
            } else if (id == BUTTON_MODE2) {
                // SW4 / GPIO19: copy all PDFs from Documents to the SD card.
                if (editing || running) {
                    continue;
                }
                if (!g_config.mode2.enabled) {
                    continue;
                }
                g_config.mode2.action = MODE2_ACTION_COPY_PDFS;
                if (mode2_start()) {
                    running = true;
                    copy_running = true;
                    copy_led_on = false;
                    copy_led_next_ms = now_ms;
                    led_set_off();
                } else {
                    logging_log('E', "PDF copy action could not start");
                    led_set_error(LED_ERROR_ACTION);
                }
            } else if (id == BUTTON_MODE3) {
                // SW3 / GPIO18: toggle the config drive.
                if (running) {
                    continue;
                }
                if (editing) {
                    mode3_exit();
                    editing = false;
                    ui_reload_config();
                    led_set_off();
                } else if (mode3_enter()) {
                    editing = true;
                    led_set_solid(LED_GREEN);
                } else {
                    logging_log('E', "Could not enter config mode");
                    led_set_error(LED_ERROR_ACTION);
                }
            }
        }

        if (running) {
            const action_result_t result = mode2_task(now_ms);
            if (result != ACTION_RESULT_RUNNING) {
                running = false;
                copy_running = false;
                gpio_put(BOARD_LED_RED_GPIO, 1);
                led_set_off();
            }
        }
        if (copy_running && running && now_ms >= copy_led_next_ms) {
            copy_led_on = !copy_led_on;
            gpio_put(BOARD_LED_RED_GPIO, copy_led_on ? 0 : 1);
            copy_led_next_ms = now_ms + 300u;
        }
        if (editing) {
            mode3_task(now_ms);
        }

        cdc_cli_task(now_ms);
        led_task(now_ms);
        watchdog_update();
    }
}
