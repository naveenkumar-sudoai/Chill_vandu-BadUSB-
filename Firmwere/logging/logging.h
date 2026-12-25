/*
 * Lightweight logging:
 *   - runtime log lines go to the CDC serial terminal (best effort), and
 *   - one boot record is appended to /chill_vandu/logs/boot.log.
 *
 * No logging operation is allowed to block enumeration or USB operation.
 */

#ifndef CHILL_VANDU_LOGGING_H
#define CHILL_VANDU_LOGGING_H

#include <stdbool.h>

#include "storage/storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHILL_VANDU_FW_VERSION "0.1.0"

void logging_init(void);

// Prefix characters: 'I' info, 'W' warning, 'E' error, 'D' debug.
void logging_log(char level, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

// Append a boot record to the SD/fallback log file if LOG_TO_SD is enabled.
// storage_name should be a short printable string such as "SD",
// "QSPI_FALLBACK" or "NONE".
void logging_boot_record(const char *storage_name, bool config_issue,
                         bool watchdog_reset);

#ifdef __cplusplus
}
#endif

#endif
