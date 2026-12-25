#include "logging/logging.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "config/config.h"
#include "ff.h"
#include "pico/unique_id.h"
#include "storage/storage.h"

#include "usb/usb_cdc.h"

#define BOOT_LOG_MAX_BYTES 32768u

static bool s_logging_ready;

static bool log_to_sd_enabled(void) {
    return g_config.system.log_to_sd;
}

void logging_init(void) {
    s_logging_ready = true;
}

void logging_log(char level, const char *fmt, ...) {
    if (!s_logging_ready || !g_config.system.cdc_enabled) {
        return;
    }
    if (!usb_cdc_connected()) {
        return;
    }

    char message[200];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(message, sizeof(message), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }

    char line[208];
    const int line_len = snprintf(line, sizeof(line), "[%c] %s\r\n", level,
                                  message);
    if (line_len > 0) {
        usb_cdc_write_str(line);
    }
}

static bool boot_log_append(const char *line, size_t len) {
    const char *prefix = storage_fs_prefix();
    if (prefix == NULL) {
        return false;
    }
    char path[80];
    const int n = snprintf(path, sizeof(path), "%s/chill_vandu/logs/boot.log",
                           prefix);
    if (n < 0 || (size_t)n >= sizeof(path)) {
        return false;
    }

    FILINFO info;
    if (f_stat(path, &info) == FR_OK && info.fsize > BOOT_LOG_MAX_BYTES) {
        (void)f_unlink(path);
    }

    FIL file;
    FRESULT fr = f_open(&file, path,
                        FA_OPEN_APPEND | FA_WRITE | FA_OPEN_ALWAYS);
    if (fr != FR_OK) {
        return false;
    }
    UINT written = 0;
    const bool ok =
        f_write(&file, line, (UINT)len, &written) == FR_OK &&
        written == (UINT)len;
    (void)f_sync(&file);
    (void)f_close(&file);
    return ok;
}

void logging_boot_record(const char *storage_name, bool config_issue,
                         bool watchdog_reset) {
    if (!s_logging_ready || !log_to_sd_enabled() || !storage_fs_ready()) {
        return;
    }

    char board_id[17];
    pico_get_unique_board_id_string(board_id, sizeof(board_id));
    const char *reset = watchdog_reset ? "watchdog" : "power-on";

    char line[256];
    const int n = snprintf(
        line, sizeof(line),
        "boot fw=%s reset=%s storage=%s config=%s board_id=%s\n",
        CHILL_VANDU_FW_VERSION, reset,
        storage_name != NULL ? storage_name : "NONE",
        config_issue ? "defaults/warning" : "ok", board_id);
    if (n < 0 || (size_t)n >= sizeof(line)) {
        return;
    }
    (void)boot_log_append(line, (size_t)n);
}
