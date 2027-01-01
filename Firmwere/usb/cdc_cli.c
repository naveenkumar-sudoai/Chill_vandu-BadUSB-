#include "usb/cdc_cli.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "config/config.h"
#include "logging/logging.h"
#include "storage/storage.h"
#include "ui/ui.h"
#include "usb/usb.h"
#include "usb/usb_cdc.h"
#include "usb/usb_msc.h"

#define CLI_LINE_MAX 384u

static char s_line[CLI_LINE_MAX];
static size_t s_line_len;
static bool s_line_overflow;
static bool s_was_connected;
static bool s_ignore_lf;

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

static bool starts_with_ci(const char *text, const char *prefix) {
    while (*prefix != '\0') {
        if (*text == '\0' ||
            toupper((unsigned char)*text) !=
                toupper((unsigned char)*prefix)) {
            return false;
        }
        ++text;
        ++prefix;
    }
    return true;
}

static char *skip_spaces(char *s) {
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

static void cli_write(const char *text) {
    (void)usb_cdc_write_str(text);
}

static void cli_printf(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));

static void cli_printf(const char *fmt, ...) {
    char buffer[512];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buffer, sizeof(buffer), fmt, ap);
    va_end(ap);
    if (n > 0) {
        (void)usb_cdc_write(buffer, (size_t)(n < (int)sizeof(buffer) ? n
                                                                     : (int)sizeof(buffer) - 1));
    }
}

static const char *backend_name(storage_backend_t backend) {
    switch (backend) {
        case STORAGE_BACKEND_SD:
            return "SD";
        case STORAGE_BACKEND_FLASH:
            return "QSPI_FALLBACK";
        case STORAGE_BACKEND_NONE:
            return "NONE";
    }
    return "?";
}

static const char *file_status(bool missing, bool invalid) {
    if (missing) {
        return "missing";
    }
    if (invalid) {
        return "invalid";
    }
    return "ok";
}

static void print_prompt(void) {
    cli_write("\r\nchill> ");
}

static void print_help(void) {
    cli_write(
        "Chill Vandu Rev 2.0 configuration CLI\r\n"
        "  HELP                         show this help\r\n"
        "  VERSION                      firmware version\r\n"
        "  STATUS                       live mode/storage/USB state\r\n"
        "  SHOW [MODE1|MODE2|SYSTEM]    show RAM configuration\r\n"
        "  GET <section> <key>          show one value\r\n"
        "  SET <section> <key>=<value>  update RAM configuration\r\n"
        "  SAVE                         persist to mounted storage\r\n"
        "  RELOAD                       reload from storage (Safe Idle only)\r\n"
        "  DEFAULTS                     load safe defaults into RAM\r\n"
        "\r\n"
        "SAVE while in Editor mode requires ejecting the CHILLVANDU\r\n"
        "volume in the OS first; the device then saves and re-enumerates.\r\n");
}

static void print_status(void) {
    const storage_backend_t backend = storage_backend();
    cli_printf("state=%s\r\n", ui_state_name(ui_state()));
    cli_printf("storage=%s fs=%s fallback=%s usb_mounted=%s\r\n",
               backend_name(backend), storage_fs_ready() ? "mounted" : "unmounted",
               storage_using_fallback() ? "yes" : "no",
               usb_is_mounted() ? "yes" : "no");
    cli_printf("msc_descriptor=%s msc_active=%s host_ejected=%s\r\n",
               usb_msc_present() ? "yes" : "no",
               storage_msc_active() ? "yes" : "no",
               usb_msc_host_ejected() ? "yes" : "no");
    cli_printf("mode1=%s mode2=%s system=%s defaults_created=%s\r\n",
               file_status(g_config_status.mode1_missing,
                           g_config_status.mode1_invalid),
               file_status(g_config_status.mode2_missing,
                           g_config_status.mode2_invalid),
               file_status(g_config_status.system_missing,
                           g_config_status.system_invalid),
               g_config_status.created_defaults ? "yes" : "no");
    cli_printf("host_os=%s cdc_enabled=%d log_to_sd=%d\r\n",
               config_host_os_name(g_config.system.host_os),
               g_config.system.cdc_enabled ? 1 : 0,
               g_config.system.log_to_sd ? 1 : 0);
}

static void print_mode1(void) {
    cli_printf("MODE1 ENABLED=%d\r\n", g_config.mode1.enabled ? 1 : 0);
    cli_printf("MODE1 MESSAGE=%s\r\n", g_config.mode1.message);
    cli_printf("MODE1 DELAY_MS=%u\r\n",
               (unsigned)g_config.mode1.delay_ms);
    cli_printf("MODE1 OPEN_EDITOR=%d\r\n",
               g_config.mode1.open_editor ? 1 : 0);
    cli_printf("MODE1 OPEN_DELAY_MS=%u\r\n",
               (unsigned)g_config.mode1.open_delay_ms);
}

static void print_mode2(void) {
    cli_printf("MODE2 ENABLED=%d\r\n", g_config.mode2.enabled ? 1 : 0);
    cli_printf("MODE2 ACTION=%s\r\n",
               config_mode2_action_name(g_config.mode2.action));
    cli_printf("MODE2 URL=%s\r\n", g_config.mode2.url);
    cli_printf("MODE2 MESSAGE=%s\r\n", g_config.mode2.message);
    cli_printf("MODE2 OPEN_BROWSER=%d\r\n",
               g_config.mode2.open_browser ? 1 : 0);
    cli_printf("MODE2 PRESS_ENTER=%d\r\n",
               g_config.mode2.press_enter ? 1 : 0);
    cli_printf("MODE2 SOURCE_DIR=%s\r\n", g_config.mode2.source_dir);
    cli_printf("MODE2 DEST_DIR=%s\r\n", g_config.mode2.dest_dir);
    cli_printf("MODE2 FILES=%s\r\n", g_config.mode2.files);
    cli_printf("MODE2 AUTHORIZED=%d\r\n",
               g_config.mode2.authorized ? 1 : 0);
    cli_printf("MODE2 DELAY_MS=%u\r\n",
               (unsigned)g_config.mode2.delay_ms);
    cli_printf("MODE2 OPEN_DELAY_MS=%u\r\n",
               (unsigned)g_config.mode2.open_delay_ms);
}

static void print_system(void) {
    cli_printf("SYSTEM HOST_OS=%s\r\n",
               config_host_os_name(g_config.system.host_os));
    cli_printf("SYSTEM CDC_ENABLED=%d\r\n",
               g_config.system.cdc_enabled ? 1 : 0);
    cli_printf("SYSTEM LOG_TO_SD=%d\r\n",
               g_config.system.log_to_sd ? 1 : 0);
    cli_printf("SYSTEM SELECT_TIMEOUT_MS=%u\r\n",
               (unsigned)g_config.system.select_timeout_ms);
    cli_printf("SYSTEM BACKUP_WINDOW_MS=%lu\r\n",
               (unsigned long)g_config.system.backup_window_ms);
    cli_printf("SYSTEM MSC_MOUNT_DELAY_MS=%u\r\n",
               (unsigned)g_config.system.msc_mount_delay_ms);
}

static void print_section(config_section_t section) {
    switch (section) {
        case CONFIG_SECTION_MODE1:
            print_mode1();
            break;
        case CONFIG_SECTION_MODE2:
            print_mode2();
            break;
        case CONFIG_SECTION_SYSTEM:
            print_system();
            break;
    }
}

static void cmd_set(char *args) {
    if (!ui_cli_allowed()) {
        cli_write("ERR: configuration is locked while a mode is selected or "
                  "executing\r\n");
        return;
    }

    char *section_token = skip_spaces(args);
    char *space = section_token;
    while (*space != '\0' && *space != ' ' && *space != '\t') {
        ++space;
    }
    if (*space == '\0') {
        cli_write("ERR: usage: SET <MODE1|MODE2|SYSTEM> <KEY>=<VALUE>\r\n");
        return;
    }
    *space = '\0';
    char *rest = skip_spaces(space + 1);

    config_section_t section;
    if (!config_parse_section(section_token, &section)) {
        cli_write("ERR: section must be MODE1, MODE2 or SYSTEM\r\n");
        return;
    }

    char *equals = strchr(rest, '=');
    if (equals == NULL) {
        cli_write("ERR: expected KEY=VALUE\r\n");
        return;
    }
    *equals = '\0';
    char *key = rest;
    char *value = skip_spaces(equals + 1);
    trim_right(key);
    trim_right(value);
    if (*key == '\0' || *value == '\0') {
        cli_write("ERR: empty key or value\r\n");
        return;
    }

    char err[96];
    if (!config_apply(section, key, value, err, sizeof(err))) {
        cli_printf("ERR: %s\r\n", err);
        return;
    }
    cli_write("OK (RAM only; run SAVE to persist)\r\n");
}

static void cmd_get(char *args) {
    char *section_token = skip_spaces(args);
    char *space = section_token;
    while (*space != '\0' && *space != ' ' && *space != '\t') {
        ++space;
    }
    if (*space == '\0') {
        cli_write("ERR: usage: GET <MODE1|MODE2|SYSTEM> <KEY>\r\n");
        return;
    }
    *space = '\0';
    char *key = skip_spaces(space + 1);
    trim_right(key);

    config_section_t section;
    if (!config_parse_section(section_token, &section)) {
        cli_write("ERR: section must be MODE1, MODE2 or SYSTEM\r\n");
        return;
    }

    // Reuse the exact canonical SHOW output by matching keys explicitly.
    if (section == CONFIG_SECTION_MODE1) {
        if (eq_ci(key, "ENABLED")) {
            cli_printf("MODE1 ENABLED=%d\r\n",
                       g_config.mode1.enabled ? 1 : 0);
        } else if (eq_ci(key, "MESSAGE") || eq_ci(key, "MSG")) {
            cli_printf("MODE1 MESSAGE=%s\r\n", g_config.mode1.message);
        } else if (eq_ci(key, "DELAY_MS") || eq_ci(key, "DELAY")) {
            cli_printf("MODE1 DELAY_MS=%u\r\n",
                       (unsigned)g_config.mode1.delay_ms);
        } else if (eq_ci(key, "OPEN_EDITOR")) {
            cli_printf("MODE1 OPEN_EDITOR=%d\r\n",
                       g_config.mode1.open_editor ? 1 : 0);
        } else if (eq_ci(key, "OPEN_DELAY_MS")) {
            cli_printf("MODE1 OPEN_DELAY_MS=%u\r\n",
                       (unsigned)g_config.mode1.open_delay_ms);
        } else {
            cli_write("ERR: unknown MODE1 key\r\n");
        }
        return;
    }
    if (section == CONFIG_SECTION_MODE2) {
        if (eq_ci(key, "ENABLED")) {
            cli_printf("MODE2 ENABLED=%d\r\n",
                       g_config.mode2.enabled ? 1 : 0);
        } else if (eq_ci(key, "ACTION")) {
            cli_printf("MODE2 ACTION=%s\r\n",
                       config_mode2_action_name(g_config.mode2.action));
        } else if (eq_ci(key, "URL")) {
            cli_printf("MODE2 URL=%s\r\n", g_config.mode2.url);
        } else if (eq_ci(key, "MESSAGE") || eq_ci(key, "MSG")) {
            cli_printf("MODE2 MESSAGE=%s\r\n", g_config.mode2.message);
        } else if (eq_ci(key, "OPEN_BROWSER")) {
            cli_printf("MODE2 OPEN_BROWSER=%d\r\n",
                       g_config.mode2.open_browser ? 1 : 0);
        } else if (eq_ci(key, "PRESS_ENTER")) {
            cli_printf("MODE2 PRESS_ENTER=%d\r\n",
                       g_config.mode2.press_enter ? 1 : 0);
        } else if (eq_ci(key, "SOURCE_DIR")) {
            cli_printf("MODE2 SOURCE_DIR=%s\r\n", g_config.mode2.source_dir);
        } else if (eq_ci(key, "DEST_DIR")) {
            cli_printf("MODE2 DEST_DIR=%s\r\n", g_config.mode2.dest_dir);
        } else if (eq_ci(key, "FILES")) {
            cli_printf("MODE2 FILES=%s\r\n", g_config.mode2.files);
        } else if (eq_ci(key, "AUTHORIZED")) {
            cli_printf("MODE2 AUTHORIZED=%d\r\n",
                       g_config.mode2.authorized ? 1 : 0);
        } else if (eq_ci(key, "DELAY_MS") || eq_ci(key, "DELAY")) {
            cli_printf("MODE2 DELAY_MS=%u\r\n",
                       (unsigned)g_config.mode2.delay_ms);
        } else if (eq_ci(key, "OPEN_DELAY_MS")) {
            cli_printf("MODE2 OPEN_DELAY_MS=%u\r\n",
                       (unsigned)g_config.mode2.open_delay_ms);
        } else {
            cli_write("ERR: unknown MODE2 key\r\n");
        }
        return;
    }
    if (eq_ci(key, "HOST_OS")) {
        cli_printf("SYSTEM HOST_OS=%s\r\n",
                   config_host_os_name(g_config.system.host_os));
    } else if (eq_ci(key, "CDC_ENABLED")) {
        cli_printf("SYSTEM CDC_ENABLED=%d\r\n",
                   g_config.system.cdc_enabled ? 1 : 0);
    } else if (eq_ci(key, "LOG_TO_SD")) {
        cli_printf("SYSTEM LOG_TO_SD=%d\r\n",
                   g_config.system.log_to_sd ? 1 : 0);
    } else if (eq_ci(key, "SELECT_TIMEOUT_MS")) {
        cli_printf("SYSTEM SELECT_TIMEOUT_MS=%u\r\n",
                   (unsigned)g_config.system.select_timeout_ms);
    } else if (eq_ci(key, "BACKUP_WINDOW_MS")) {
        cli_printf("SYSTEM BACKUP_WINDOW_MS=%lu\r\n",
                   (unsigned long)g_config.system.backup_window_ms);
    } else if (eq_ci(key, "MSC_MOUNT_DELAY_MS")) {
        cli_printf("SYSTEM MSC_MOUNT_DELAY_MS=%u\r\n",
                   (unsigned)g_config.system.msc_mount_delay_ms);
    } else {
        cli_write("ERR: unknown SYSTEM key\r\n");
    }
}

static void cmd_show(char *args) {
    args = skip_spaces(args);
    trim_right(args);
    if (*args == '\0' || eq_ci(args, "ALL")) {
        print_mode1();
        print_mode2();
        print_system();
        return;
    }
    config_section_t section;
    if (!config_parse_section(args, &section)) {
        cli_write("ERR: usage: SHOW [MODE1|MODE2|SYSTEM]\r\n");
        return;
    }
    print_section(section);
}

static void cmd_save_editor(void) {
    if (!ui_cli_allowed() || ui_state() != UI_EDITOR) {
        cli_write("ERR: SAVE requires Safe Idle or Editor mode\r\n");
        return;
    }
    if (!usb_is_mounted() || usb_reenumeration_busy()) {
        cli_write("ERR: USB is re-enumerating; try again shortly\r\n");
        return;
    }
    if (!storage_msc_active()) {
        cli_write("ERR: editor storage is not exposed\r\n");
        return;
    }
    if (!usb_msc_host_ejected()) {
        cli_write(
            "ERR: eject the CHILLVANDU volume in your OS first, then run "
            "SAVE.  The device will save and re-enumerate USB.\r\n");
        return;
    }

    const storage_backend_t exposed = storage_backend();
    logging_log('I', "SAVE requested in Editor mode");
    storage_msc_end();
    const bool refreshed = storage_refresh();
    const storage_backend_t current = storage_backend();
    bool saved = false;
    if (refreshed && current == exposed) {
        saved = config_save_all();
    }
    storage_unmount();
    bool reexposed = false;
    if (current != STORAGE_BACKEND_NONE) {
        reexposed = storage_msc_begin(current);
    }
    usb_reenumerate();

    if (saved && reexposed) {
        cli_write("OK: saved; USB re-enumerating\r\n");
    } else if (current != exposed) {
        cli_write("ERR: storage media changed; SAVE aborted\r\n");
    } else {
        cli_write("ERR: SAVE failed\r\n");
    }
}

static void cmd_save(void) {
    if (ui_state() == UI_EDITOR) {
        cmd_save_editor();
        return;
    }
    if (ui_state() != UI_SAFE_IDLE) {
        cli_write("ERR: SAVE requires Safe Idle or Editor mode\r\n");
        return;
    }
    if (!storage_fs_ready()) {
        cli_write("ERR: no writable storage is mounted\r\n");
        return;
    }
    if (!config_save_all()) {
        cli_write("ERR: SAVE failed\r\n");
        return;
    }
    cli_printf("OK: saved to %s\r\n", backend_name(storage_backend()));
    ui_reload_config();
}

static void cmd_reload(void) {
    if (ui_state() != UI_SAFE_IDLE) {
        cli_write("ERR: RELOAD is only available in Safe Idle\r\n");
        return;
    }
    if (!storage_fs_ready()) {
        cli_write("ERR: no storage is mounted\r\n");
        return;
    }
    ui_reload_config();
    cli_write("OK: configuration reloaded\r\n");
}

static void cmd_defaults(void) {
    if (!ui_cli_allowed()) {
        cli_write("ERR: configuration is locked while a mode is selected or "
                  "executing\r\n");
        return;
    }
    config_defaults(&g_config);
    cli_write("OK: safe defaults loaded into RAM (run SAVE to persist)\r\n");
}

static void process_line(char *line) {
    line = skip_spaces(line);
    trim_right(line);
    if (*line == '\0') {
        return;
    }

    if (eq_ci(line, "HELP") || eq_ci(line, "?")) {
        print_help();
    } else if (eq_ci(line, "VERSION")) {
        cli_printf("Chill Vandu Rev 2.0 firmware %s\r\n",
                   CHILL_VANDU_FW_VERSION);
    } else if (eq_ci(line, "STATUS")) {
        print_status();
    } else if (starts_with_ci(line, "SHOW")) {
        char *args = line + 4;
        if (*args != '\0' && !isspace((unsigned char)*args)) {
            cli_write("ERR: usage: SHOW [MODE1|MODE2|SYSTEM]\r\n");
        } else {
            cmd_show(args);
        }
    } else if (starts_with_ci(line, "SET")) {
        char *args = line + 3;
        if (*args != '\0' && !isspace((unsigned char)*args)) {
            cli_write("ERR: usage: SET <section> <KEY>=<VALUE>\r\n");
        } else {
            cmd_set(args);
        }
    } else if (starts_with_ci(line, "GET")) {
        char *args = line + 3;
        if (*args != '\0' && !isspace((unsigned char)*args)) {
            cli_write("ERR: usage: GET <section> <KEY>\r\n");
        } else {
            cmd_get(args);
        }
    } else if (eq_ci(line, "SAVE")) {
        cmd_save();
    } else if (eq_ci(line, "RELOAD")) {
        cmd_reload();
    } else if (eq_ci(line, "DEFAULTS")) {
        cmd_defaults();
    } else {
        cli_write("ERR: unknown command (HELP for list)\r\n");
    }
}

static void reset_line(void) {
    s_line_len = 0;
    s_line[0] = '\0';
    s_line_overflow = false;
    s_ignore_lf = false;
}

void cdc_cli_init(void) {
    reset_line();
    s_was_connected = false;
}

void cdc_cli_task(uint32_t now_ms) {
    (void)now_ms;

    // CDC_ENABLED=0 prevents a new session, but an already-connected session
    // is allowed to finish so a user who sets CDC_ENABLED=0 can still run
    // SAVE to persist the change.
    if (!g_config.system.cdc_enabled && !s_was_connected) {
        return;
    }

    const bool connected = usb_cdc_connected();
    if (!connected) {
        s_was_connected = false;
        return;
    }

    if (!s_was_connected) {
        s_was_connected = true;
        reset_line();
        cli_write("\r\nChill Vandu Rev 2.0 configuration CLI\r\n"
                  "Type HELP for commands.\r\n");
        cli_write("chill> ");
    }

    uint8_t bytes[32];
    const size_t count = usb_cdc_read(bytes, sizeof(bytes));
    for (size_t i = 0; i < count; ++i) {
        const uint8_t ch = bytes[i];

        if (ch == '\r') {
            cli_write("\r\n");
            if (s_line_overflow) {
                cli_write("ERR: line too long\r\n");
                reset_line();
                cli_write("chill> ");
                continue;
            }
            process_line(s_line);
            s_ignore_lf = true;
            s_line_len = 0;
            s_line[0] = '\0';
            cli_write("chill> ");
        } else if (ch == '\n') {
            if (s_ignore_lf) {
                s_ignore_lf = false;
                continue;
            }
            cli_write("\r\n");
            if (s_line_overflow) {
                cli_write("ERR: line too long\r\n");
                reset_line();
                cli_write("chill> ");
                continue;
            }
            process_line(s_line);
            s_line_len = 0;
            s_line[0] = '\0';
            cli_write("chill> ");
        } else if (ch == 0x08 || ch == 0x7F) {
            s_ignore_lf = false;
            if (s_line_len > 0 && !s_line_overflow) {
                --s_line_len;
                s_line[s_line_len] = '\0';
                cli_write("\b \b");
            }
        } else if (ch >= 32u && ch <= 126u) {
            s_ignore_lf = false;
            if (s_line_len + 1u < sizeof(s_line) && !s_line_overflow) {
                s_line[s_line_len++] = (char)ch;
                s_line[s_line_len] = '\0';
                const char echo[2] = {(char)ch, '\0'};
                cli_write(echo);
            } else {
                s_line_overflow = true;
            }
        }
    }
}
