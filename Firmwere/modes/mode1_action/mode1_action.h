#ifndef CHILL_VANDU_MODE1_ACTION_H
#define CHILL_VANDU_MODE1_ACTION_H

#include <stdbool.h>
#include <stdint.h>

#include "modes/action.h"

#ifdef __cplusplus
extern "C" {
#endif

// Start Mode 1 (safe text-demonstration).  Returns false if the mode is
// disabled or cannot be launched safely on the configured host OS.
bool mode1_start(void);

action_result_t mode1_task(uint32_t now_ms);

// Abort typing, release all HID keys, and return to idle.
void mode1_cancel(void);

#ifdef __cplusplus
}
#endif

#endif
