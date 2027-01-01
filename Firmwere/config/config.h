/*
 * Runtime configuration for Chill Vandu Rev 2.0.
 *
 * Plain key=value text files live under /chill_vandu/config on either the
 * microSD card or the QSPI fallback volume.  The parser is deliberately
 * strict: an unknown key, malformed line, or out-of-range value invalidates
 * that file, and the entire file is replaced by safe defaults.
 */

#ifndef CHILL_VANDU_CONFIG_H
#define CHILL_VANDU_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CFG_MODE1_MESSAGE_MAX  192
#define CFG_MODE2_URL_MAX      255
#define CFG_MODE2_MESSAGE_MAX  192
#define CFG_MODE2_SOURCE_MAX   160
#define CFG_MODE2_DEST_MAX     128
#define CFG_MODE2_FILES_MAX    255
#define CFG_MAX_BACKUP_FILES   16

typedef enum {
    HOST_OS_WINDOWS = 0,
    HOST_OS_MACOS,
    HOST_OS_LINUX,
} host_os_t;

typedef enum {
    MODE2_ACTION_RICKROLL = 0,
    MODE2_ACTION_BACKUP_DEMO,
    MODE2_ACTION_BROWSER_TYPE,
    MODE2_ACTION_COPY_PDFS,
} mode2_action_t;

typedef struct {
    bool enabled;
    char message[CFG_MODE1_MESSAGE_MAX + 1];
    uint16_t delay_ms;
    bool open_editor;
    uint16_t open_delay_ms;
} mode1_config_t;

typedef struct {
    bool enabled;
    mode2_action_t action;
    char url[CFG_MODE2_URL_MAX + 1];
    char message[CFG_MODE2_MESSAGE_MAX + 1];
    bool open_browser;
    bool press_enter;
    char source_dir[CFG_MODE2_SOURCE_MAX + 1];
    char dest_dir[CFG_MODE2_DEST_MAX + 1];
    char files[CFG_MODE2_FILES_MAX + 1];
    bool authorized;
    uint16_t delay_ms;
    uint16_t open_delay_ms;
} mode2_config_t;

typedef struct {
    host_os_t host_os;
    bool cdc_enabled;
    bool log_to_sd;
    uint16_t select_timeout_ms;
    uint32_t backup_window_ms;
    uint16_t msc_mount_delay_ms;
} system_config_t;

typedef struct {
    mode1_config_t mode1;
    mode2_config_t mode2;
    system_config_t system;
} chill_config_t;

typedef struct {
    bool mode1_missing;
    bool mode1_invalid;
    bool mode2_missing;
    bool mode2_invalid;
    bool system_missing;
    bool system_invalid;
    bool created_defaults;
} config_status_t;

typedef enum {
    CONFIG_SECTION_MODE1 = 0,
    CONFIG_SECTION_MODE2,
    CONFIG_SECTION_SYSTEM,
} config_section_t;

extern chill_config_t g_config;
extern config_status_t g_config_status;

// Fill cfg with the safe defaults.
void config_defaults(chill_config_t *cfg);

// Initialize RAM config to defaults and clear status.  Does not touch storage.
void config_init(void);

// Clear status flags (used at the start of a reload).
void config_status_reset(void);

// Create /chill_vandu layout and any missing default config files.  Never
// overwrites an existing file.  Returns true if the filesystem is available
// and the operation completed (even if nothing needed to be created).
bool config_seed_missing(void);

// Read and validate all three files from the mounted FatFs volume.  Files
// that are missing or invalid are replaced by defaults in RAM (the on-disk
// file is never silently modified).  Returns true only if all three files
// were present and valid.
bool config_load_all(void);

// True if the current config session should be reported as an error/warning:
// missing/invalid files or freshly-created defaults.
bool config_has_issue(void);

// Parse a section name ("MODE1", "MODE2", "SYSTEM").
bool config_parse_section(const char *name, config_section_t *section);
const char *config_section_name(config_section_t section);
const char *config_host_os_name(host_os_t os);
const char *config_mode2_action_name(mode2_action_t action);

// Apply one key/value pair to the live config.  The update is atomic: on
// failure, g_config is unchanged.  This is used by both the file parser and
// the CDC CLI.
bool config_apply(config_section_t section, const char *key,
                  const char *value, char *err, size_t errlen);

// Persist all three files to the mounted filesystem.  Fails if the
// filesystem is not mounted or any write fails.
bool config_save_all(void);

// Deep-validate a config structure (used before saving).
bool config_validate(const chill_config_t *cfg, char *err, size_t errlen);

const chill_config_t *config_get(void);

#ifdef __cplusplus
}
#endif

#endif
