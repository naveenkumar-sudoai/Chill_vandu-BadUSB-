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

// The demo stops by itself after this time 0u = run until stopped.
#define TROLL_RUN_LIMIT_MS            300000u

// Mouse action duration and report interval.
#define TROLL_MOUSE_DURATION_MS       1500u
#define TROLL_MOUSE_STEP_MS           20u

// Random typing action.
#define TROLL_TYPING_MAX_CHARS        20u
#define TROLL_TYPING_KEY_DELAY_MS     18u

// Optional Win+L lock action.  Keep disabled by default because the user
// must be able to get back into the guest session.
#define TROLL_ENABLE_LOCK             0

#endif
