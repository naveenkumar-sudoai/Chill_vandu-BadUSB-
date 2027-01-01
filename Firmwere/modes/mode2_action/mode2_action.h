#ifndef CHILL_VANDU_MODE2_ACTION_H
#define CHILL_VANDU_MODE2_ACTION_H

#include <stdbool.h>
#include <stdint.h>

#include "modes/action.h"

#ifdef __cplusplus
extern "C" {
#endif

// Start Mode 2.  Supports ACTION=rickroll, browser_type, backup_demo and
// copy_pdfs (authorized PDF copy from the host Documents folder to microSD).
bool mode2_start(void);

action_result_t mode2_task(uint32_t now_ms);

// Abort and, for backup_demo, tear down the MSC interface safely.
void mode2_cancel(void);

#ifdef __cplusplus
}
#endif

#endif
