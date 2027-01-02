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

// Delay between prank triggers.  A small random jitter is added.
#define TROLL_ACTION_INTERVAL_MS      5000u
#define TROLL_ACTION_JITTER_MS        1000u

// How long each random typing / Alt+F4 / mouse-jiggle effect stays active.
// New random effects can start while previous effects are still running.
#define TROLL_EFFECT_DURATION_MS      15000u

// The demo runs until GPIO20 is pressed again or the board is unplugged.
#define TROLL_RUN_LIMIT_MS            0u

// Mouse report interval for the jiggle effect.
#define TROLL_MOUSE_STEP_MS           20u

// Random typing rate and repeated Alt+F4 rate.
#define TROLL_TYPING_KEY_DELAY_MS     30u
#define TROLL_ALTF4_INTERVAL_MS       1500u

// GPIO19 one-shot Notepad sequence.
#define TROLL_NOTEPAD_DELAY_MS        10000u
#define TROLL_NOTEPAD_KEY_DELAY_MS    45u
#define TROLL_NOTEPAD_ZOOM_STEPS      10u

#endif
