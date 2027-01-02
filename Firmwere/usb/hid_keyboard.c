#include "usb/hid_keyboard.h"

#include <string.h>

#include "class/hid/hid.h"
#include "tusb.h"

/*
 * TinyUSB's HID_ASCII_TO_KEYCODE table is a 128-entry {shift, keycode} map
 * for the US keyboard layout.  Using it keeps the key mapping consistent
 * with the HID boot keyboard report format.
 */
static uint8_t const s_ascii_to_keycode[128][2] = {HID_ASCII_TO_KEYCODE};

static uint8_t s_last_report[8];
static uint8_t s_led_state;

#ifdef CHILL_VANDU_FUN_TROLL
#define CHILL_HID_KEYBOARD_REPORT_ID 1u
#else
#define CHILL_HID_KEYBOARD_REPORT_ID 0u
#endif

void hid_keyboard_init(void) {
    memset(s_last_report, 0, sizeof(s_last_report));
    s_led_state = 0;
}

bool hid_keyboard_ready(void) {
    return tud_hid_ready();
}

bool hid_keyboard_send(uint8_t modifier, uint8_t keycode) {
    uint8_t report[8] = {0};
    report[0] = modifier;
    report[2] = keycode;

    if (!tud_hid_ready()) {
        return false;
    }
    if (!tud_hid_keyboard_report(CHILL_HID_KEYBOARD_REPORT_ID, modifier,
                                 &report[2])) {
        return false;
    }
    memcpy(s_last_report, report, sizeof(s_last_report));
    return true;
}

bool hid_keyboard_release(void) {
    if (!tud_hid_ready()) {
        return false;
    }
    const uint8_t zero[6] = {0};
    if (!tud_hid_keyboard_report(CHILL_HID_KEYBOARD_REPORT_ID, 0, zero)) {
        return false;
    }
    memset(s_last_report, 0, sizeof(s_last_report));
    return true;
}

bool hid_keyboard_ascii_to_key(char c, uint8_t *modifier, uint8_t *keycode) {
    const uint8_t ch = (uint8_t)c;
    if (ch >= 128u || modifier == NULL || keycode == NULL) {
        return false;
    }
    bool shift = s_ascii_to_keycode[ch][0] != 0;
    const uint8_t key = s_ascii_to_keycode[ch][1];
    if (key == 0u) {
        return false;
    }
    // Caps Lock flips the meaning of the Shift modifier for alphabetic keys.
    // The host normally sends the LED output report after enumeration.
    const bool letter = (ch >= 'a' && ch <= 'z') ||
                        (ch >= 'A' && ch <= 'Z');
    if (letter && (s_led_state & KEYBOARD_LED_CAPSLOCK)) {
        shift = !shift;
    }
    *modifier = shift ? KEYBOARD_MODIFIER_LEFTSHIFT : 0u;
    *keycode = key;
    return true;
}

uint8_t hid_keyboard_leds(void) {
    return s_led_state;
}

// ---------------------------------------------------------------------------
// TinyUSB HID callbacks
// ---------------------------------------------------------------------------

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type, uint8_t *buffer,
                               uint16_t reqlen) {
    if (report_type != HID_REPORT_TYPE_INPUT || buffer == NULL) {
        return 0;
    }
#ifdef CHILL_VANDU_FUN_TROLL
    if (instance != 0u || report_id == 2u) {
        // FUN_troll uses one composite HID interface: keyboard report ID 1
        // and mouse report ID 2.  Return a zero 5-byte mouse report if asked.
        const uint16_t mouse_len = reqlen < 5u ? reqlen : 5u;
        memset(buffer, 0, mouse_len);
        return mouse_len;
    }
#else
    (void)instance;
    (void)report_id;
#endif
    const uint16_t len =
        reqlen < sizeof(s_last_report) ? reqlen : sizeof(s_last_report);
    memcpy(buffer, s_last_report, len);
    return len;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize) {
    (void)instance;
    (void)report_id;
    if (report_type == HID_REPORT_TYPE_OUTPUT && buffer != NULL &&
        bufsize >= 1u) {
        s_led_state = buffer[0];
    }
}

void tud_hid_set_protocol_cb(uint8_t instance, uint8_t protocol) {
    (void)instance;
    (void)protocol;
}

bool tud_hid_set_idle_cb(uint8_t instance, uint8_t idle_rate) {
    (void)instance;
    (void)idle_rate;
    return true;
}
