#include "config/config.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ff.h"
#include "storage/storage.h"

#define CFG_ROOT                "/chill_vandu"
#define CFG_CONFIG_DIR          "/chill_vandu/config"
#define CFG_PATH_SYSTEM         "/chill_vandu/config/system.txt"
#define CFG_PATH_MODE1          "/chill_vandu/config/mode1.txt"
#define CFG_PATH_MODE2          "/chill_vandu/config/mode2.txt"
#define CFG_FILE_MAX_BYTES      4096u
#define CFG_PATH_MAX            96u
#define CFG_FORMAT_MAX          1536u

chill_config_t g_config;
config_status_t g_config_status;

static uint8_t s_file_buf[CFG_FILE_MAX_BYTES + 1];
static chill_config_t s_apply_tmp;
static chill_config_t s_load_tmp;
static chill_config_t s_defaults_tmp;

// ---------------------------------------------------------------------------
// Defaults and small helpers
// ---------------------------------------------------------------------------

static void set_err(char *err, size_t errlen, const char *fmt, ...) {
    if (err != NULL && errlen > 0) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(err, errlen, fmt, ap);
        va_end(ap);
    }
}

static void copy_cstr(char *dst, size_t dst_size, const char *src) {
    if (dst_size == 0) {
        return;
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

static bool eq_ci(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool parse_bool_value(const char *value, bool *out) {
    if (strcmp(value, "0") == 0) {
        *out = false;
        return true;
    }
    if (strcmp(value, "1") == 0) {
        *out = true;
        return true;
    }
    return false;
}

static bool parse_uint_value(const char *value, uint32_t min, uint32_t max,
                             uint32_t *out) {
    if (value == NULL || *value == '\0') {
        return false;
    }
    uint32_t result = 0;
    for (const char *p = value; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        const uint32_t digit = (uint32_t)(*p - '0');
        if (result > (UINT32_MAX - digit) / 10u) {
            return false;
        }
        result = result * 10u + digit;
    }
    if (result < min || result > max) {
        return false;
    }
    *out = result;
    return true;
}

static bool printable_ascii(const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p != 0; ++p) {
        if (*p < 32u || *p > 126u) {
            return false;
        }
    }
    return true;
}

static bool path_safe_chars(const char *s, bool allow_colon_backslash) {
    for (const unsigned char *p = (const unsigned char *)s; *p != 0; ++p) {
        const bool alnum =
            (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9');
        const bool common = (*p == ' ') || (*p == '.') || (*p == '_') ||
                            (*p == '-') || (*p == '/');
        const bool windows =
            allow_colon_backslash && (*p == ':' || *p == '\\');
        if (!(alnum || common || windows)) {
            return false;
        }
    }
    return true;
}

static bool valid_url(const char *url) {
    if (url == NULL) {
        return false;
    }
    const size_t len = strlen(url);
    if (len < 8u || len > CFG_MODE2_URL_MAX) {
        return false;
    }
    if (strncmp(url, "http://", 7) != 0 &&
        strncmp(url, "https://", 8) != 0) {
        return false;
    }
    for (const unsigned char *p = (const unsigned char *)url; *p != 0; ++p) {
        if (*p < 33u || *p > 126u) {
            return false;
        }
        // These characters are unnecessary in the demonstration URLs and
        // are rejected to keep the HID-typed launcher safe on every host.
        if (*p == '"' || *p == '\\' || *p == '`' || *p == '$') {
            return false;
        }
    }
    return true;
}

static bool valid_source_dir(const char *dir) {
    const size_t len = strlen(dir);
    if (len == 0 || len > CFG_MODE2_SOURCE_MAX) {
        return false;
    }
    if (!path_safe_chars(dir, true)) {
        return false;
    }
    // Refuse traversal components.  Backup only ever reads the configured
    // directory; this also prevents accidental escape in generated scripts.
    if (strstr(dir, "..") != NULL) {
        return false;
    }
    return true;
}

static bool valid_dest_dir(const char *dir) {
    static const char prefix[] = "/chill_vandu/backups";
    const size_t plen = sizeof(prefix) - 1;
    if (strncmp(dir, prefix, plen) != 0) {
        return false;
    }
    const size_t len = strlen(dir);
    if (len > CFG_MODE2_DEST_MAX) {
        return false;
    }
    const char *rest = dir + plen;
    if (*rest == '\0') {
        return true;
    }
    if (*rest != '/') {
        return false;
    }
    while (*rest != '\0') {
        if (*rest != '/') {
            return false;
        }
        ++rest;
        if (*rest == '\0') {
            return false;
        }
        const char *segment = rest;
        while (*rest != '\0' && *rest != '/') {
            const unsigned char c = (unsigned char)*rest;
            const bool ok = (c >= 'a' && c <= 'z') ||
                            (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                            c == '-';
            if (!ok) {
                return false;
            }
            ++rest;
        }
        if ((size_t)(rest - segment) == 0 ||
            ((rest - segment) == 2 && segment[0] == '.' &&
             segment[1] == '.')) {
            return false;
        }
    }
    return true;
}

static bool valid_file_list(const char *files) {
    const size_t len = strlen(files);
    if (len == 0 || len > CFG_MODE2_FILES_MAX) {
        return false;
    }
    unsigned count = 0;
    const char *p = files;
    while (true) {
        const char *comma = strchr(p, ',');
        const size_t raw_len =
            comma != NULL ? (size_t)(comma - p) : strlen(p);
        const char *start = p;
        const char *end = p + raw_len;
        while (start < end && (*start == ' ' || *start == '\t')) {
            ++start;
        }
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        const size_t name_len = (size_t)(end - start);
        if (name_len == 0 || name_len > 64u) {
            return false;
        }
        if (name_len == 2 && start[0] == '.' && start[1] == '.') {
            return false;
        }
        for (size_t i = 0; i < name_len; ++i) {
            const unsigned char c = (unsigned char)start[i];
            const bool ok = (c >= 'a' && c <= 'z') ||
                            (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == ' ' || c == '.' ||
                            c == '_' || c == '-';
            if (!ok) {
                return false;
            }
        }
        ++count;
        if (count > CFG_MAX_BACKUP_FILES) {
            return false;
        }
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
        if (*p == '\0') {
            return false;
        }
    }
    return true;
}

// Canonicalise "test1.txt, test2.txt" to "test1.txt,test2.txt".  Internal
// spaces in a filename are preserved.
static bool normalize_file_list(const char *src, char *dst, size_t dst_size) {
    size_t out = 0;
    bool first = true;
    const char *p = src;
    for (;;) {
        const char *comma = strchr(p, ',');
        const size_t raw_len =
            comma != NULL ? (size_t)(comma - p) : strlen(p);
        const char *start = p;
        const char *end = p + raw_len;
        while (start < end && (*start == ' ' || *start == '\t')) {
            ++start;
        }
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        if (!first) {
            if (out + 1u >= dst_size) {
                return false;
            }
            dst[out++] = ',';
        }
        const size_t len = (size_t)(end - start);
        if (len == 0 || out + len >= dst_size) {
            return false;
        }
        memcpy(dst + out, start, len);
        out += len;
        first = false;
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }
    dst[out] = '\0';
    return true;
}

static bool set_string(char *dst, size_t dst_size, const char *value,
                       char *err, size_t errlen) {
    const size_t len = strlen(value);
    if (len == 0 || len >= dst_size) {
        set_err(err, errlen, "value is empty or too long (max %u)",
                (unsigned)(dst_size - 1));
        return false;
    }
    memcpy(dst, value, len + 1);
    return true;
}

// ---------------------------------------------------------------------------
// Defaults
// ---------------------------------------------------------------------------

void config_defaults(chill_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));

    cfg->mode1.enabled = true;
    copy_cstr(cfg->mode1.message, sizeof(cfg->mode1.message),
              "You are hacked!");
    cfg->mode1.delay_ms = 10;
    cfg->mode1.open_editor = true;
    cfg->mode1.open_delay_ms = 1500;

    cfg->mode2.enabled = true;
    cfg->mode2.action = MODE2_ACTION_RICKROLL;
    copy_cstr(cfg->mode2.url, sizeof(cfg->mode2.url),
              "https://www.youtube.com/watch?v=dQw4w9WgXcQ");
    copy_cstr(cfg->mode2.message, sizeof(cfg->mode2.message),
              "Hello from Chill Vandu");
    cfg->mode2.open_browser = true;
    cfg->mode2.press_enter = true;
    copy_cstr(cfg->mode2.source_dir, sizeof(cfg->mode2.source_dir),
              "C:\\TestDocs");
    copy_cstr(cfg->mode2.dest_dir, sizeof(cfg->mode2.dest_dir),
              "/chill_vandu/backups");
    copy_cstr(cfg->mode2.files, sizeof(cfg->mode2.files),
              "test1.txt,test2.txt");
    cfg->mode2.authorized = false;
    cfg->mode2.delay_ms = 15;
    cfg->mode2.open_delay_ms = 2500;

    cfg->system.host_os = HOST_OS_WINDOWS;
    cfg->system.cdc_enabled = true;
    cfg->system.log_to_sd = true;
    cfg->system.select_timeout_ms = 15000;
    cfg->system.backup_window_ms = 30000;
    cfg->system.msc_mount_delay_ms = 2500;
}

void config_init(void) {
    config_defaults(&g_config);
    config_status_reset();
}

void config_status_reset(void) {
    memset(&g_config_status, 0, sizeof(g_config_status));
}

const chill_config_t *config_get(void) {
    return &g_config;
}

const char *config_section_name(config_section_t section) {
    switch (section) {
        case CONFIG_SECTION_MODE1:
            return "MODE1";
        case CONFIG_SECTION_MODE2:
            return "MODE2";
        case CONFIG_SECTION_SYSTEM:
            return "SYSTEM";
    }
    return "?";
}

bool config_parse_section(const char *name, config_section_t *section) {
    if (name == NULL || section == NULL) {
        return false;
    }
    if (eq_ci(name, "MODE1")) {
        *section = CONFIG_SECTION_MODE1;
        return true;
    }
    if (eq_ci(name, "MODE2")) {
        *section = CONFIG_SECTION_MODE2;
        return true;
    }
    if (eq_ci(name, "SYSTEM")) {
        *section = CONFIG_SECTION_SYSTEM;
        return true;
    }
    return false;
}

const char *config_host_os_name(host_os_t os) {
    switch (os) {
        case HOST_OS_WINDOWS:
            return "windows";
        case HOST_OS_MACOS:
            return "macos";
        case HOST_OS_LINUX:
            return "linux";
    }
    return "windows";
}

const char *config_mode2_action_name(mode2_action_t action) {
    switch (action) {
        case MODE2_ACTION_RICKROLL:
            return "rickroll";
        case MODE2_ACTION_BACKUP_DEMO:
            return "backup_demo";
        case MODE2_ACTION_BROWSER_TYPE:
            return "browser_type";
        case MODE2_ACTION_COPY_PDFS:
            return "copy_pdfs";
    }
    return "rickroll";
}

// ---------------------------------------------------------------------------
// Per-key validation/apply
// ---------------------------------------------------------------------------

static bool apply_mode1(chill_config_t *cfg, const char *key,
                        const char *value, char *err, size_t errlen) {
    uint32_t number = 0;
    bool flag = false;

    if (eq_ci(key, "ENABLED")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "ENABLED must be 0 or 1");
            return false;
        }
        cfg->mode1.enabled = flag;
        return true;
    }
    if (eq_ci(key, "MESSAGE") || eq_ci(key, "MSG")) {
        if (strlen(value) > CFG_MODE1_MESSAGE_MAX ||
            !printable_ascii(value) || strlen(value) == 0) {
            set_err(err, errlen,
                    "MESSAGE must be 1..%u printable ASCII characters",
                    CFG_MODE1_MESSAGE_MAX);
            return false;
        }
        return set_string(cfg->mode1.message, sizeof(cfg->mode1.message),
                          value, err, errlen);
    }
    if (eq_ci(key, "DELAY_MS") || eq_ci(key, "DELAY")) {
        if (!parse_uint_value(value, 1, 2000, &number)) {
            set_err(err, errlen, "DELAY_MS must be 1..2000");
            return false;
        }
        cfg->mode1.delay_ms = (uint16_t)number;
        return true;
    }
    if (eq_ci(key, "OPEN_EDITOR")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "OPEN_EDITOR must be 0 or 1");
            return false;
        }
        cfg->mode1.open_editor = flag;
        return true;
    }
    if (eq_ci(key, "OPEN_DELAY_MS")) {
        if (!parse_uint_value(value, 100, 10000, &number)) {
            set_err(err, errlen, "OPEN_DELAY_MS must be 100..10000");
            return false;
        }
        cfg->mode1.open_delay_ms = (uint16_t)number;
        return true;
    }
    set_err(err, errlen, "unknown MODE1 key '%s'", key);
    return false;
}

static bool apply_mode2(chill_config_t *cfg, const char *key,
                        const char *value, char *err, size_t errlen) {
    uint32_t number = 0;
    bool flag = false;

    if (eq_ci(key, "ENABLED")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "ENABLED must be 0 or 1");
            return false;
        }
        cfg->mode2.enabled = flag;
        return true;
    }
    if (eq_ci(key, "ACTION")) {
        if (eq_ci(value, "rickroll")) {
            cfg->mode2.action = MODE2_ACTION_RICKROLL;
            return true;
        }
        if (eq_ci(value, "backup_demo")) {
            cfg->mode2.action = MODE2_ACTION_BACKUP_DEMO;
            return true;
        }
        if (eq_ci(value, "browser_type")) {
            cfg->mode2.action = MODE2_ACTION_BROWSER_TYPE;
            return true;
        }
        if (eq_ci(value, "copy_pdfs")) {
            cfg->mode2.action = MODE2_ACTION_COPY_PDFS;
            return true;
        }
        set_err(err, errlen,
                "ACTION must be rickroll, backup_demo, browser_type or "
                "copy_pdfs");
        return false;
    }
    if (eq_ci(key, "URL")) {
        if (!valid_url(value)) {
            set_err(err, errlen,
                    "URL must be an http(s) URL with safe printable characters");
            return false;
        }
        return set_string(cfg->mode2.url, sizeof(cfg->mode2.url), value, err,
                          errlen);
    }
    if (eq_ci(key, "OPEN_BROWSER")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "OPEN_BROWSER must be 0 or 1");
            return false;
        }
        cfg->mode2.open_browser = flag;
        return true;
    }
    if (eq_ci(key, "MESSAGE") || eq_ci(key, "MSG")) {
        if (strlen(value) > CFG_MODE2_MESSAGE_MAX ||
            !printable_ascii(value) || strlen(value) == 0) {
            set_err(err, errlen,
                    "MESSAGE must be 1..%u printable ASCII characters",
                    CFG_MODE2_MESSAGE_MAX);
            return false;
        }
        return set_string(cfg->mode2.message, sizeof(cfg->mode2.message),
                          value, err, errlen);
    }
    if (eq_ci(key, "PRESS_ENTER")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "PRESS_ENTER must be 0 or 1");
            return false;
        }
        cfg->mode2.press_enter = flag;
        return true;
    }
    if (eq_ci(key, "SOURCE_DIR")) {
        if (!valid_source_dir(value)) {
            set_err(err, errlen,
                    "SOURCE_DIR contains unsupported characters or '..'");
            return false;
        }
        return set_string(cfg->mode2.source_dir,
                          sizeof(cfg->mode2.source_dir), value, err, errlen);
    }
    if (eq_ci(key, "DEST_DIR")) {
        if (!valid_dest_dir(value)) {
            set_err(err, errlen,
                    "DEST_DIR must be /chill_vandu/backups[/safe/segments]");
            return false;
        }
        return set_string(cfg->mode2.dest_dir, sizeof(cfg->mode2.dest_dir),
                          value, err, errlen);
    }
    if (eq_ci(key, "FILES")) {
        if (!valid_file_list(value)) {
            set_err(err, errlen,
                    "FILES must be up to %u comma-separated base names",
                    CFG_MAX_BACKUP_FILES);
            return false;
        }
        char normalized[CFG_MODE2_FILES_MAX + 1];
        if (!normalize_file_list(value, normalized, sizeof(normalized))) {
            set_err(err, errlen, "FILES list is too long or malformed");
            return false;
        }
        return set_string(cfg->mode2.files, sizeof(cfg->mode2.files),
                          normalized, err, errlen);
    }
    if (eq_ci(key, "AUTHORIZED")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "AUTHORIZED must be 0 or 1");
            return false;
        }
        cfg->mode2.authorized = flag;
        return true;
    }
    if (eq_ci(key, "DELAY_MS") || eq_ci(key, "DELAY")) {
        if (!parse_uint_value(value, 1, 2000, &number)) {
            set_err(err, errlen, "DELAY_MS must be 1..2000");
            return false;
        }
        cfg->mode2.delay_ms = (uint16_t)number;
        return true;
    }
    if (eq_ci(key, "OPEN_DELAY_MS")) {
        if (!parse_uint_value(value, 100, 10000, &number)) {
            set_err(err, errlen, "OPEN_DELAY_MS must be 100..10000");
            return false;
        }
        cfg->mode2.open_delay_ms = (uint16_t)number;
        return true;
    }
    set_err(err, errlen, "unknown MODE2 key '%s'", key);
    return false;
}

static bool apply_system(chill_config_t *cfg, const char *key,
                         const char *value, char *err, size_t errlen) {
    uint32_t number = 0;
    bool flag = false;

    if (eq_ci(key, "HOST_OS")) {
        if (eq_ci(value, "windows")) {
            cfg->system.host_os = HOST_OS_WINDOWS;
        } else if (eq_ci(value, "macos")) {
            cfg->system.host_os = HOST_OS_MACOS;
        } else if (eq_ci(value, "linux")) {
            cfg->system.host_os = HOST_OS_LINUX;
        } else {
            set_err(err, errlen, "HOST_OS must be windows, macos or linux");
            return false;
        }
        return true;
    }
    if (eq_ci(key, "CDC_ENABLED")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "CDC_ENABLED must be 0 or 1");
            return false;
        }
        cfg->system.cdc_enabled = flag;
        return true;
    }
    if (eq_ci(key, "LOG_TO_SD")) {
        if (!parse_bool_value(value, &flag)) {
            set_err(err, errlen, "LOG_TO_SD must be 0 or 1");
            return false;
        }
        cfg->system.log_to_sd = flag;
        return true;
    }
    if (eq_ci(key, "SELECT_TIMEOUT_MS")) {
        if (!parse_uint_value(value, 3000, 120000, &number)) {
            set_err(err, errlen, "SELECT_TIMEOUT_MS must be 3000..120000");
            return false;
        }
        cfg->system.select_timeout_ms = (uint16_t)number;
        return true;
    }
    if (eq_ci(key, "BACKUP_WINDOW_MS")) {
        if (!parse_uint_value(value, 5000, 600000, &number)) {
            set_err(err, errlen, "BACKUP_WINDOW_MS must be 5000..600000");
            return false;
        }
        cfg->system.backup_window_ms = number;
        return true;
    }
    if (eq_ci(key, "MSC_MOUNT_DELAY_MS")) {
        if (!parse_uint_value(value, 500, 15000, &number)) {
            set_err(err, errlen, "MSC_MOUNT_DELAY_MS must be 500..15000");
            return false;
        }
        cfg->system.msc_mount_delay_ms = (uint16_t)number;
        return true;
    }
    set_err(err, errlen, "unknown SYSTEM key '%s'", key);
    return false;
}

static bool apply_section(chill_config_t *cfg, config_section_t section,
                          const char *key, const char *value, char *err,
                          size_t errlen) {
    switch (section) {
        case CONFIG_SECTION_MODE1:
            return apply_mode1(cfg, key, value, err, errlen);
        case CONFIG_SECTION_MODE2:
            return apply_mode2(cfg, key, value, err, errlen);
        case CONFIG_SECTION_SYSTEM:
            return apply_system(cfg, key, value, err, errlen);
    }
    set_err(err, errlen, "unknown section");
    return false;
}

bool config_apply(config_section_t section, const char *key,
                  const char *value, char *err, size_t errlen) {
    if (key == NULL || value == NULL || *key == '\0') {
        set_err(err, errlen, "empty key or value");
        return false;
    }

    s_apply_tmp = g_config;
    const bool ok = apply_section(&s_apply_tmp, section, key, value, err,
                                  errlen);
    if (ok) {
        g_config = s_apply_tmp;
    }
    return ok;
}

// ---------------------------------------------------------------------------
// File formatting/saving
// ---------------------------------------------------------------------------

static int format_file(config_section_t section, const chill_config_t *cfg,
                       char *out, size_t out_size) {
    int n = -1;
    switch (section) {
        case CONFIG_SECTION_MODE1:
            n = snprintf(
                out, out_size,
                "# Chill Vandu Rev 2.0 - Mode 1 action\n"
                "# Safe text-injection demo: opens an editor and types MESSAGE.\n"
                "ENABLED=%d\n"
                "MESSAGE=%s\n"
                "DELAY_MS=%u\n"
                "OPEN_EDITOR=%d\n"
                "OPEN_DELAY_MS=%u\n",
                cfg->mode1.enabled ? 1 : 0, cfg->mode1.message,
                (unsigned)cfg->mode1.delay_ms,
                cfg->mode1.open_editor ? 1 : 0,
                (unsigned)cfg->mode1.open_delay_ms);
            break;
        case CONFIG_SECTION_MODE2:
            n = snprintf(
                out, out_size,
                "# Chill Vandu Rev 2.0 - Mode 2 action\n"
                "# ACTION=rickroll, backup_demo, browser_type or copy_pdfs.\n"
                "# browser_type opens URL, waits, types MESSAGE and optionally\n"
                "# presses Enter.  backup_demo requires AUTHORIZED=1 and\n"
                "# generates Windows helper scripts under /chill_vandu/host.\n"
                "ENABLED=%d\n"
                "ACTION=%s\n"
                "URL=%s\n"
                "MESSAGE=%s\n"
                "OPEN_BROWSER=%d\n"
                "PRESS_ENTER=%d\n"
                "SOURCE_DIR=%s\n"
                "DEST_DIR=%s\n"
                "FILES=%s\n"
                "AUTHORIZED=%d\n"
                "DELAY_MS=%u\n"
                "OPEN_DELAY_MS=%u\n",
                cfg->mode2.enabled ? 1 : 0,
                config_mode2_action_name(cfg->mode2.action), cfg->mode2.url,
                cfg->mode2.message, cfg->mode2.open_browser ? 1 : 0,
                cfg->mode2.press_enter ? 1 : 0, cfg->mode2.source_dir,
                cfg->mode2.dest_dir, cfg->mode2.files,
                cfg->mode2.authorized ? 1 : 0,
                (unsigned)cfg->mode2.delay_ms,
                (unsigned)cfg->mode2.open_delay_ms);
            break;
        case CONFIG_SECTION_SYSTEM:
            n = snprintf(
                out, out_size,
                "# Chill Vandu Rev 2.0 - system configuration\n"
                "HOST_OS=%s\n"
                "CDC_ENABLED=%d\n"
                "LOG_TO_SD=%d\n"
                "SELECT_TIMEOUT_MS=%u\n"
                "BACKUP_WINDOW_MS=%lu\n"
                "MSC_MOUNT_DELAY_MS=%u\n",
                config_host_os_name(cfg->system.host_os),
                cfg->system.cdc_enabled ? 1 : 0,
                cfg->system.log_to_sd ? 1 : 0,
                (unsigned)cfg->system.select_timeout_ms,
                (unsigned long)cfg->system.backup_window_ms,
                (unsigned)cfg->system.msc_mount_delay_ms);
            break;
    }
    if (n < 0 || (size_t)n >= out_size) {
        return -1;
    }
    return n;
}

static bool make_path(const char *rel, char *out, size_t out_size) {
    const char *prefix = storage_fs_prefix();
    if (prefix == NULL) {
        return false;
    }
    const int n = snprintf(out, out_size, "%s%s", prefix, rel);
    return n > 0 && (size_t)n < out_size;
}

static bool write_text(const char *rel, const char *text, size_t len) {
    char path[CFG_PATH_MAX];
    if (!make_path(rel, path, sizeof(path))) {
        return false;
    }
    FIL file;
    FRESULT fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return false;
    }
    UINT written = 0;
    const bool ok = f_write(&file, text, (UINT)len, &written) == FR_OK &&
                    written == (UINT)len;
    (void)f_sync(&file);
    (void)f_close(&file);
    return ok;
}

static bool ensure_dirs(void) {
    static const char *const dirs[] = {
        CFG_ROOT, CFG_CONFIG_DIR, "/chill_vandu/backups",
        "/chill_vandu/logs", "/chill_vandu/host",
    };
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
        char path[CFG_PATH_MAX];
        if (!make_path(dirs[i], path, sizeof(path))) {
            return false;
        }
        const FRESULT fr = f_mkdir(path);
        if (fr != FR_OK && fr != FR_EXIST) {
            return false;
        }
    }
    return true;
}

bool config_seed_missing(void) {
    if (!storage_fs_ready() || !ensure_dirs()) {
        return false;
    }

    static const char *const paths[] = {
        CFG_PATH_SYSTEM,
        CFG_PATH_MODE1,
        CFG_PATH_MODE2,
    };
    static const config_section_t sections[] = {
        CONFIG_SECTION_SYSTEM,
        CONFIG_SECTION_MODE1,
        CONFIG_SECTION_MODE2,
    };

    config_defaults(&s_defaults_tmp);
    static char text[CFG_FORMAT_MAX];

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        char path[CFG_PATH_MAX];
        if (!make_path(paths[i], path, sizeof(path))) {
            return false;
        }
        FILINFO info;
        const FRESULT st = f_stat(path, &info);
        if (st == FR_NO_FILE) {
            const int n =
                format_file(sections[i], &s_defaults_tmp, text, sizeof(text));
            if (n < 0 || !write_text(paths[i], text, (size_t)n)) {
                return false;
            }
            g_config_status.created_defaults = true;
        } else if (st != FR_OK) {
            return false;
        }
    }
    return true;
}

bool config_save_all(void) {
    if (!storage_fs_ready() || !ensure_dirs()) {
        return false;
    }
    static const char *const paths[] = {
        CFG_PATH_SYSTEM,
        CFG_PATH_MODE1,
        CFG_PATH_MODE2,
    };
    static const config_section_t sections[] = {
        CONFIG_SECTION_SYSTEM,
        CONFIG_SECTION_MODE1,
        CONFIG_SECTION_MODE2,
    };
    static char text[CFG_FORMAT_MAX];

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        const int n = format_file(sections[i], &g_config, text, sizeof(text));
        if (n < 0 || !write_text(paths[i], text, (size_t)n)) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// File parsing
// ---------------------------------------------------------------------------

typedef enum {
    FILE_RESULT_OK = 0,
    FILE_RESULT_MISSING,
    FILE_RESULT_INVALID,
} file_result_t;

static char *trim_left(char *s) {
    while (*s == ' ' || *s == '\t') {
        ++s;
    }
    return s;
}

static void trim_right(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
}

static void strip_inline_comment(char *line) {
    for (char *p = line; *p != '\0'; ++p) {
        if (*p != '#') {
            continue;
        }
        if (p == line || p[-1] == ' ' || p[-1] == '\t') {
            *p = '\0';
            return;
        }
    }
}

static void uppercase_key(char *key) {
    for (char *p = key; *p != '\0'; ++p) {
        *p = (char)toupper((unsigned char)*p);
    }
}

static file_result_t load_section(config_section_t section, const char *rel,
                                  chill_config_t *inout) {
    char path[CFG_PATH_MAX];
    if (!make_path(rel, path, sizeof(path))) {
        return FILE_RESULT_MISSING;
    }

    FIL file;
    FRESULT fr = f_open(&file, path, FA_READ);
    if (fr == FR_NO_FILE) {
        return FILE_RESULT_MISSING;
    }
    if (fr != FR_OK) {
        return FILE_RESULT_INVALID;
    }

    const FSIZE_t file_size = f_size(&file);
    if (file_size > CFG_FILE_MAX_BYTES) {
        (void)f_close(&file);
        return FILE_RESULT_INVALID;
    }
    UINT got = 0;
    fr = f_read(&file, s_file_buf, (UINT)file_size, &got);
    (void)f_close(&file);
    if (fr != FR_OK || got != (UINT)file_size) {
        return FILE_RESULT_INVALID;
    }

    // Embedded NULs are never valid in a text configuration file.
    if (memchr(s_file_buf, '\0', got) != NULL) {
        return FILE_RESULT_INVALID;
    }
    s_file_buf[got] = '\0';

    s_load_tmp = *inout;

    char *line = (char *)s_file_buf;
    while (line != NULL) {
        char *next = strchr(line, '\n');
        if (next != NULL) {
            *next = '\0';
            ++next;
        }
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\r') {
            line[len - 1] = '\0';
        }

        line = trim_left(line);
        strip_inline_comment(line);
        trim_right(line);
        if (*line != '\0') {
            char *eq = strchr(line, '=');
            if (eq == NULL) {
                return FILE_RESULT_INVALID;
            }
            *eq = '\0';
            char *key = line;
            char *value = eq + 1;
            trim_right(key);
            value = trim_left(value);
            trim_right(value);
            uppercase_key(key);

            if (*key == '\0' || *value == '\0') {
                return FILE_RESULT_INVALID;
            }

            char err[64];
            if (!apply_section(&s_load_tmp, section, key, value, err,
                               sizeof(err))) {
                return FILE_RESULT_INVALID;
            }
        }
        line = next;
    }

    *inout = s_load_tmp;
    return FILE_RESULT_OK;
}

bool config_load_all(void) {
    config_defaults(&g_config);
    g_config_status.mode1_missing = false;
    g_config_status.mode1_invalid = false;
    g_config_status.mode2_missing = false;
    g_config_status.mode2_invalid = false;
    g_config_status.system_missing = false;
    g_config_status.system_invalid = false;

    if (!storage_fs_ready()) {
        g_config_status.mode1_missing = true;
        g_config_status.mode2_missing = true;
        g_config_status.system_missing = true;
        return false;
    }

    bool all_ok = true;

    file_result_t r =
        load_section(CONFIG_SECTION_MODE1, CFG_PATH_MODE1, &g_config);
    if (r == FILE_RESULT_MISSING) {
        g_config_status.mode1_missing = true;
        all_ok = false;
    } else if (r == FILE_RESULT_INVALID) {
        g_config_status.mode1_invalid = true;
        all_ok = false;
    }

    r = load_section(CONFIG_SECTION_MODE2, CFG_PATH_MODE2, &g_config);
    if (r == FILE_RESULT_MISSING) {
        g_config_status.mode2_missing = true;
        all_ok = false;
    } else if (r == FILE_RESULT_INVALID) {
        g_config_status.mode2_invalid = true;
        all_ok = false;
    }

    r = load_section(CONFIG_SECTION_SYSTEM, CFG_PATH_SYSTEM, &g_config);
    if (r == FILE_RESULT_MISSING) {
        g_config_status.system_missing = true;
        all_ok = false;
    } else if (r == FILE_RESULT_INVALID) {
        g_config_status.system_invalid = true;
        all_ok = false;
    }
    return all_ok;
}

bool config_has_issue(void) {
    return g_config_status.mode1_missing || g_config_status.mode1_invalid ||
           g_config_status.mode2_missing || g_config_status.mode2_invalid ||
           g_config_status.system_missing || g_config_status.system_invalid ||
           g_config_status.created_defaults;
}

bool config_validate(const chill_config_t *cfg, char *err, size_t errlen) {
    if (cfg == NULL) {
        set_err(err, errlen, "null config");
        return false;
    }

    static char text[CFG_FORMAT_MAX];
    for (int i = 0; i < 3; ++i) {
        const config_section_t section = (config_section_t)i;
        if (format_file(section, cfg, text, sizeof(text)) < 0) {
            set_err(err, errlen, "configuration does not serialize");
            return false;
        }
    }

    if (!printable_ascii(cfg->mode1.message) ||
        strlen(cfg->mode1.message) == 0 ||
        strlen(cfg->mode1.message) > CFG_MODE1_MESSAGE_MAX) {
        set_err(err, errlen, "MODE1 MESSAGE invalid");
        return false;
    }
    if (!valid_url(cfg->mode2.url)) {
        set_err(err, errlen, "MODE2 URL invalid");
        return false;
    }
    if (!printable_ascii(cfg->mode2.message) ||
        strlen(cfg->mode2.message) == 0 ||
        strlen(cfg->mode2.message) > CFG_MODE2_MESSAGE_MAX) {
        set_err(err, errlen, "MODE2 MESSAGE invalid");
        return false;
    }
    if (!valid_source_dir(cfg->mode2.source_dir)) {
        set_err(err, errlen, "MODE2 SOURCE_DIR invalid");
        return false;
    }
    if (!valid_dest_dir(cfg->mode2.dest_dir)) {
        set_err(err, errlen, "MODE2 DEST_DIR invalid");
        return false;
    }
    if (!valid_file_list(cfg->mode2.files)) {
        set_err(err, errlen, "MODE2 FILES invalid");
        return false;
    }
    return true;
}
