#include "usb/usb.h"

#include <stdbool.h>

#include "pico/time.h"
#include "tusb.h"

#include "logging/logging.h"
#include "usb/hid_keyboard.h"
#include "usb/usb_msc.h"

volatile bool g_usb_include_msc;

static bool s_ready;
static bool s_reenumerate_pending;
static volatile bool s_awaiting_mount;
static uint32_t s_reenumerate_ms;

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

bool usb_init(void) {
    // TinyUSB 0.18 roothub initialization.  RP2040 native USB is always full
    // speed; no PIO USB or external PHY is used on this board.
    const tusb_rhport_init_t rh_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL,
    };
    if (!tusb_init(0, &rh_init)) {
        logging_log('E', "TinyUSB init failed");
        return false;
    }

#ifdef CHILL_VANDU_ALWAYS_MSC
    g_usb_include_msc = true;
#else
    g_usb_include_msc = false;
#endif
    s_ready = true;
    s_reenumerate_pending = false;
    s_awaiting_mount = false;
    return true;
}

void usb_reenumerate(void) {
    if (!s_ready) {
        return;
    }
    // Removing the pull-up for >= 80 ms makes every host observe a detach
    // before the new configuration descriptor is presented.
    tud_disconnect();
    hid_keyboard_init();
    usb_msc_reset_host_state();
    s_reenumerate_ms = now_ms();
    s_reenumerate_pending = true;
    s_awaiting_mount = true;
}

void usb_set_msc_present(bool present) {
#ifdef CHILL_VANDU_ALWAYS_MSC
    // The minimal browser firmware keeps the MSC interface in the
    // configuration so entering/exiting config does not reconnect USB.
    // Media readiness is still controlled by storage_msc_begin/end().
    (void)present;
    g_usb_include_msc = true;
    return;
#endif
    if (g_usb_include_msc == present) {
        return;
    }
    g_usb_include_msc = present;
    if (s_ready) {
        usb_reenumerate();
    }
}

bool usb_msc_present(void) {
    return g_usb_include_msc;
}

bool usb_reenumeration_busy(void) {
    return s_reenumerate_pending || s_awaiting_mount;
}

void usb_task(void) {
    if (!s_ready) {
        return;
    }
    tud_task();

    if (s_reenumerate_pending && (now_ms() - s_reenumerate_ms) >= 80u) {
        tud_connect();
        s_reenumerate_pending = false;
    }
}

bool usb_is_mounted(void) {
    return s_ready && tud_mounted();
}

// TinyUSB device callbacks.  s_awaiting_mount is cleared only by a fresh
// SET_CONFIGURATION after our deliberate disconnect, so action modes never
// mistake the old enumeration for the new one.
void tud_mount_cb(void) {
    s_awaiting_mount = false;
}

void tud_umount_cb(void) {
    // The next mount callback marks the new enumeration as complete.
    hid_keyboard_init();
}
