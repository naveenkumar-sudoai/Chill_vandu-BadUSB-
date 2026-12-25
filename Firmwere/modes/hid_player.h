/*
 * Small non-blocking HID script player.
 *
 * A mode builds a static array of key/text/wait steps; the player advances
 * them from the main loop while keeping TinyUSB serviced and allowing the
 * UI to abort (button press, USB disconnect) at any time.
 */

#ifndef CHILL_VANDU_HID_PLAYER_H
#define CHILL_VANDU_HID_PLAYER_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HID_STEP_KEY = 0,
    HID_STEP_TEXT,
    HID_STEP_WAIT,
} hid_step_type_t;

typedef struct {
    hid_step_type_t type;
    uint8_t modifier;
    uint8_t keycode;
    uint32_t wait_ms;
    const char *text;
} hid_step_t;

typedef struct {
    const hid_step_t *steps;
    size_t step_count;
    size_t step_index;
    size_t text_index;
    uint8_t phase;
    uint32_t deadline_ms;
    uint16_t inter_key_delay_ms;
    bool finished;
    bool failed;
} hid_player_t;

void hid_player_start(hid_player_t *player, const hid_step_t *steps,
                      size_t step_count, uint16_t inter_key_delay_ms);

// Advance the script.  Call frequently; returns true when the script is
// finished (successfully or with failure).  Safe to call after finish.
bool hid_player_task(hid_player_t *player, uint32_t now_ms);

// Release any held key and mark the player finished.
void hid_player_abort(hid_player_t *player);

// Convenience constructors.
#define HID_KEY_STEP(mod, key) \
    { .type = HID_STEP_KEY, .modifier = (mod), .keycode = (key) }
#define HID_TEXT_STEP(str) \
    { .type = HID_STEP_TEXT, .text = (str) }
#define HID_WAIT_STEP(ms) \
    { .type = HID_STEP_WAIT, .wait_ms = (ms) }

#ifdef __cplusplus
}
#endif

#endif
