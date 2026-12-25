/*
 * Debounced mode-button handling with short/long press detection.
 *
 * Buttons are active-low with internal pull-ups (no external pull-ups on
 * the board).  A long press event is emitted once at ~1.5 s while the
 * button remains held; a short press event is emitted on release.
 */

#ifndef CHILL_VANDU_BUTTON_H
#define CHILL_VANDU_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUTTON_MODE1 = 0,  // SW2, GPIO20
    BUTTON_MODE2,      // SW4, GPIO19
    BUTTON_MODE3,      // SW3, GPIO18
    BUTTON_COUNT,
} button_id_t;

typedef enum {
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_SHORT,
    BUTTON_EVENT_LONG,
} button_event_t;

void button_init(void);
void button_task(uint32_t now_ms);

// Pop the oldest queued event.  Returns false when the queue is empty.
bool button_take_event(button_id_t *id, button_event_t *event);

bool button_is_down(button_id_t id);

#ifdef __cplusplus
}
#endif

#endif
