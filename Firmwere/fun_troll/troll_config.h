/*
 * FUN_troll bench firmware configuration.
 *
 * This is a separate, disposable HID test image.  It does not use the
 * production config files, storage, or USB MSC interface.
 */

#ifndef CHILL_VANDU_TROLL_CONFIG_H
#define CHILL_VANDU_TROLL_CONFIG_H

// Hardware button that arms/stops the demo (SW2 / GPIO20).
#define TROLL_BUTTON_GPIO             20u

// Arm delay after the button is pressed.
#define TROLL_ARM_DELAY_MS            30000u

// Delay between prank actions.  A small random jitter is added.
#define TROLL_ACTION_INTERVAL_MS      10000u
#define TROLL_ACTION_JITTER_MS        5000u

// The demo runs until GPIO20 is pressed again or the board is unplugged.
#define TROLL_RUN_LIMIT_MS            0u

// Mouse action duration and report interval.
#define TROLL_MOUSE_DURATION_MS       1500u
#define TROLL_MOUSE_STEP_MS           20u

// Random typing action.
#define TROLL_TYPING_MAX_CHARS        20u
#define TROLL_TYPING_KEY_DELAY_MS     18u

// Do not include Win+L in the random action set.
#define TROLL_ENABLE_LOCK             0

#endif
