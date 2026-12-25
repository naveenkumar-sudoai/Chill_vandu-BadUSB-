#include "modes/mode3_editor/mode3_editor.h"

#include "config/config.h"
#include "logging/logging.h"
#include "storage/storage.h"
#include "usb/usb.h"

static bool s_active;

bool mode3_enter(void) {
    if (s_active) {
        return true;
    }
    if (storage_msc_active()) {
        return false;
    }

    // Re-evaluate the media now.  If a card was inserted just before the
    // button was armed, this ensures the SD is preferred over the fallback.
    (void)storage_refresh();
    if (!storage_fs_ready()) {
        logging_log('E', "Editor mode needs microSD or QSPI fallback storage");
        return false;
    }

    // Make sure the user has editable files, then reload the RAM view from
    // the same media that will be exposed.
    config_status_reset();
    if (!config_seed_missing()) {
        logging_log('W', "Editor mode could not create missing default files");
    }
    (void)config_load_all();

    const storage_backend_t backend = storage_backend();
    if (backend == STORAGE_BACKEND_NONE) {
        return false;
    }
    storage_unmount();
    if (!storage_msc_begin(backend)) {
        (void)storage_refresh();
        logging_log('E', "Could not expose storage as a USB MSC volume");
        return false;
    }

    // HID reports are never sent in Editor mode.  Adding the MSC interface
    // changes the configuration descriptor, so a clean re-enumeration is
    // required.
    usb_set_msc_present(true);
    s_active = true;
    logging_log('I', "Editor mode active in safe mode (%s)",
                backend == STORAGE_BACKEND_SD ? "microSD" : "QSPI fallback");
    return true;
}

void mode3_task(uint32_t now_ms) {
    (void)now_ms;
}

void mode3_exit(void) {
    if (!s_active) {
        return;
    }
    storage_msc_end();
    usb_set_msc_present(false);
    (void)storage_refresh();
    s_active = false;
    logging_log('I', "Editor mode exited; returning to Safe Idle");
}

bool mode3_active(void) {
    return s_active;
}
