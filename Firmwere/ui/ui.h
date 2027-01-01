/*
 * Button/LED state machine and Safe Idle policy.
 *
 * State flow:
 *   SAFE_IDLE --short press--> MODE_SELECTED --long press--> EXECUTING
 *                                                      \------> EDITOR
 *   EXECUTING/EDITOR --short press--> SAFE_IDLE
 *
 * Cold boot always starts in SAFE_IDLE and never fires a payload.
 */

#ifndef CHILL_VANDU_UI_H
#define CHILL_VANDU_UI_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_SAFE_IDLE = 0,
    UI_MODE_SELECTED,
    UI_EXECUTING,
    UI_EDITOR,
} ui_state_t;

void ui_init(void);
void ui_task(uint32_t now_ms);

// Test-build helper: start Mode 2's browser_type action immediately when the
// caller has confirmed the host is ready.  Returns false if Mode 2 is not
// configured for browser_type or cannot start.  Production callers never use
// this, so Safe Idle remains the default.
bool ui_auto_start_mode2(uint32_t now_ms);

ui_state_t ui_state(void);
const char *ui_state_name(ui_state_t state);

// CLI config commands are safe only when no action is running and no
// editor MSC transaction is in flight.
bool ui_cli_allowed(void);

// Reload configuration from the currently mounted storage.  Called at boot
// and whenever the storage manager reports a mount/backend change.
void ui_reload_config(void);

#ifdef __cplusplus
}
#endif

#endif
