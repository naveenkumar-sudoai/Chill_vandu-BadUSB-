/*
 * Status LED pattern engine.
 *
 * All LEDs are active-low (GPIO LOW = ON).  The firmware never drives more
 * than one solid colour; error patterns blink the red LED N times.
 */

#ifndef CHILL_VANDU_LED_H
#define CHILL_VANDU_LED_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_RED = 0,
    LED_BLUE,
    LED_GREEN,
} led_color_t;

// Error blink codes.  Zero means "no error".
enum {
    LED_ERROR_NONE = 0,
    LED_ERROR_SD_FALLBACK = 1,  // microSD absent/unusable, QSPI fallback active
    LED_ERROR_CONFIG = 2,       // config missing/invalid, defaults used
    LED_ERROR_NO_STORAGE = 3,   // neither SD nor QSPI fallback available
    LED_ERROR_ACTION = 4,       // action could not start / aborted
};

void led_init(void);

// Idempotent state setters.  Repeating the same state does not restart a
// blink pattern.
void led_set_off(void);
void led_set_solid(led_color_t color);
void led_set_error(uint8_t code);

void led_task(uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
