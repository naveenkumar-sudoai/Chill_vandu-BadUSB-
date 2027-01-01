#include <stdbool.h>
#include <stdint.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#include "board/board.h"
#include "config/config.h"
#include "logging/logging.h"
#include "storage/storage.h"
#include "ui/led.h"
#include "ui/ui.h"
#include "usb/cdc_cli.h"
#include "usb/hid_keyboard.h"
#include "usb/usb.h"
#include "usb/usb_cdc.h"
#include "usb/usb_msc.h"

#define WATCHDOG_TIMEOUT_MS 8000u

static const char *backend_label(storage_backend_t backend) {
    switch (backend) {
        case STORAGE_BACKEND_SD:
            return "SD";
        case STORAGE_BACKEND_FLASH:
            return "QSPI_FALLBACK";
        case STORAGE_BACKEND_NONE:
            return "NONE";
    }
    return "NONE";
}

int main(void) {
    chill_board_init();
    chill_board_init_optional_io();

    // Configuration RAM defaults must exist before logging/USB init because
    // logging uses the CDC_ENABLED/LOG_TO_SD switches.
    config_init();
    const bool watchdog_reset = watchdog_caused_reboot();
    watchdog_enable(WATCHDOG_TIMEOUT_MS, true);
    watchdog_update();

    logging_init();
    usb_cdc_init();
    usb_msc_init();
    hid_keyboard_init();

    // Storage can block for a moment on first boot (QSPI fallback format).
    // Enumerating USB after it avoids presenting a device that cannot yet
    // service descriptors, and the watchdog is fed by storage I/O.
    storage_init();

    if (!usb_init()) {
        logging_log('E', "USB initialization failed");
    }

    // ui_init() loads/seeds the runtime configuration from the mounted
    // volume.  It also deliberately starts in Safe Idle.
    ui_init();
    logging_boot_record(backend_label(storage_backend()), config_has_issue(),
                        watchdog_reset);

#ifdef CHILL_VANDU_AUTOPLAY_BROWSER_TYPE
    // Special auto-run test build: wait briefly for the host to enumerate,
    // then auto-arm Mode 2 if it is configured as browser_type.  Holding SW3
    // during power-up keeps the board in Safe Idle/Editor for configuration.
    {
        const bool editor_requested =
            (gpio_get(BOARD_SW_MODE3_GPIO) == 0);
        const uint32_t deadline =
            to_ms_since_boot(get_absolute_time()) + 5000u;
        while (!usb_is_mounted() &&
               (int32_t)(deadline -
                         to_ms_since_boot(get_absolute_time())) > 0) {
            usb_task();
            watchdog_update();
            sleep_ms(20);
        }
        if (!editor_requested && usb_is_mounted()) {
            (void)ui_auto_start_mode2(
                to_ms_since_boot(get_absolute_time()));
        }
    }
#endif

    for (;;) {
        const uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        usb_task();
        storage_task();
        usb_cdc_task();

        ui_task(now_ms);
        cdc_cli_task(now_ms);
        led_task(now_ms);

        watchdog_update();
    }
}
