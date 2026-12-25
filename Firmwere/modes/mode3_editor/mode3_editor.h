#ifndef CHILL_VANDU_MODE3_EDITOR_H
#define CHILL_VANDU_MODE3_EDITOR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Enter the safe Editor/Programmer mode: HID stays silent, configuration
// files are seeded if missing, the selected volume is exposed as USB MSC,
// and the CDC CLI remains available.
bool mode3_enter(void);

// Cooperative hook for future editor-side status work.
void mode3_task(uint32_t now_ms);

// Disable MSC, re-enumerate without it, and remount storage for config use.
void mode3_exit(void);

bool mode3_active(void);

#ifdef __cplusplus
}
#endif

#endif
