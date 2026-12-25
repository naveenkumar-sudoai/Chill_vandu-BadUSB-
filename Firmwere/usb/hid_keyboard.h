/*
 * Boot keyboard HID report generation (US layout).
 */

#ifndef CHILL_VANDU_HID_KEYBOARD_H
#define CHILL_VANDU_HID_KEYBOARD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void hid_keyboard_init(void);

// True when the HID IN endpoint can accept another 8-byte report.
bool hid_keyboard_ready(void);

// Queue an 8-byte boot-keyboard report.  Returns false if the endpoint is not
// ready; the caller must retry rather than dropping keystrokes.
bool hid_keyboard_send(uint8_t modifier, uint8_t keycode);
bool hid_keyboard_release(void);

// Convert one ASCII byte to a HID modifier/keycode pair using the US layout.
bool hid_keyboard_ascii_to_key(char c, uint8_t *modifier, uint8_t *keycode);

uint8_t hid_keyboard_leds(void);

#ifdef __cplusplus
}
#endif

#endif
