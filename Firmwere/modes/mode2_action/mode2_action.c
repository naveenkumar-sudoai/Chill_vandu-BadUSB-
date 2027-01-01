#include "modes/mode2_action/mode2_action.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "class/hid/hid.h"
#include "ff.h"

#include "config/config.h"
#include "logging/logging.h"
#include "modes/hid_player.h"
#include "storage/storage.h"
#include "usb/hid_keyboard.h"
#include "usb/usb.h"

#define MODE2_LAUNCH_WAIT_MS      700u
#define MODE2_USB_LOSS_TIMEOUT_MS 2000u
#define MODE2_REENUM_TIMEOUT_MS   15000u

typedef enum {
    M2_STATE_IDLE = 0,
    M2_STATE_RICKROLL,
    M2_STATE_WAIT_REENUM,
    M2_STATE_WAIT_MOUNT_DELAY,
    M2_STATE_BACKUP_CMD,
    M2_STATE_BACKUP_WINDOW,
} m2_state_t;

static hid_player_t s_player;
static hid_step_t s_steps[20];
static size_t s_step_count;
static bool s_running;
static bool s_backup;
static m2_state_t s_state;
static uint32_t s_stage_ms;
static bool s_stage_started;
static bool s_usb_lost;
static uint32_t s_usb_lost_ms;
static char s_runtime_text[320];

static const char s_backup_cmd[] =
    "cmd /c for %d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do "
    "@if exist %d:\\chill_vandu\\host\\backup-demo.cmd call "
    "%d:\\chill_vandu\\host\\backup-demo.cmd";

static const char s_copy_pdfs_cmd[] =
    "cmd /c for %d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do "
    "@if exist %d:\\chill_vandu\\host\\copy-pdfs.cmd call "
    "%d:\\chill_vandu\\host\\copy-pdfs.cmd";

static const char s_copy_pdfs_linux_cmd[] =
    "sh -c 's=$(find /run/media /media -name copy-pdfs.sh -print -quit "
    "2>/dev/null); [ -n \"$s\" ] && sh \"$s\"'";

static bool appendf(char *buffer, size_t cap, size_t *offset,
                    const char *fmt, ...) {
    if (*offset >= cap) {
        return false;
    }
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buffer + *offset, cap - *offset, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= (cap - *offset)) {
        return false;
    }
    *offset += (size_t)n;
    return true;
}

static bool valid_windows_abs_dir(const char *dir) {
    return dir[0] != '\0' && isalpha((unsigned char)dir[0]) &&
           dir[1] == ':' && dir[2] == '\\' && dir[3] != '\0' &&
           strstr(dir, "..") == NULL;
}

static bool make_path(const char *rel, char *out, size_t out_size) {
    const char *prefix = storage_fs_prefix();
    if (prefix == NULL) {
        return false;
    }
    const int n = snprintf(out, out_size, "%s%s", prefix, rel);
    return n > 0 && (size_t)n < out_size;
}

static bool ensure_directory(const char *rel) {
    char path[96];
    if (!make_path(rel, path, sizeof(path))) {
        return false;
    }
    const FRESULT fr = f_mkdir(path);
    return fr == FR_OK || fr == FR_EXIST;
}

static bool write_file(const char *rel, const char *data, size_t len) {
    char path[96];
    if (!make_path(rel, path, sizeof(path))) {
        return false;
    }
    FIL file;
    FRESULT fr = f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK) {
        return false;
    }
    UINT written = 0;
    const bool ok = f_write(&file, data, (UINT)len, &written) == FR_OK &&
                    written == (UINT)len;
    (void)f_sync(&file);
    (void)f_close(&file);
    return ok;
}

static bool build_backup_ps1(char *out, size_t cap, size_t *out_len) {
    const mode2_config_t *m = &g_config.mode2;
    if (g_config.system.host_os != HOST_OS_WINDOWS ||
        !m->authorized || !valid_windows_abs_dir(m->source_dir)) {
        logging_log('E',
                    "backup_demo needs HOST_OS=windows, AUTHORIZED=1, and an "
                    "absolute Windows SOURCE_DIR");
        return false;
    }

    // Map the device-side DEST_DIR under /chill_vandu to a path relative to
    // the SD card's /chill_vandu root.
    static const char root_prefix[] = "/chill_vandu/";
    if (strncmp(m->dest_dir, root_prefix, sizeof(root_prefix) - 1) != 0) {
        logging_log('E', "DEST_DIR is outside /chill_vandu");
        return false;
    }
    char relative[CFG_MODE2_DEST_MAX + 1];
    const char *src_rel = m->dest_dir + sizeof(root_prefix) - 1;
    size_t rel_len = strlen(src_rel);
    if (rel_len == 0 || rel_len > CFG_MODE2_DEST_MAX) {
        return false;
    }
    for (size_t i = 0; i < rel_len; ++i) {
        relative[i] = (src_rel[i] == '/') ? '\\' : src_rel[i];
    }
    relative[rel_len] = '\0';

    // Build the explicit allowlist array.
    char files_array[CFG_MODE2_FILES_MAX + 128];
    size_t fa_len = 0;
    const char *p = m->files;
    unsigned file_count = 0;
    for (;;) {
        const char *comma = strchr(p, ',');
        const size_t name_len =
            comma != NULL ? (size_t)(comma - p) : strlen(p);
        if (file_count > 0) {
            if (!appendf(files_array, sizeof(files_array), &fa_len, ", ")) {
                return false;
            }
        }
        if (!appendf(files_array, sizeof(files_array), &fa_len, "'%.*s'",
                     (int)name_len, p)) {
            return false;
        }
        ++file_count;
        if (file_count > CFG_MAX_BACKUP_FILES) {
            return false;
        }
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }
    if (file_count == 0) {
        return false;
    }

    size_t off = 0;
    if (!appendf(out, cap, &off,
                 "# Generated by Chill Vandu Rev 2.0 firmware.\r\n"
                 "# Authorized backup demonstration.  Only the allowlisted "
                 "files below are copied.\r\n"
                 "$ErrorActionPreference = 'Stop'\r\n"
                 "$src = '%s'\r\n"
                 "$files = @(%s)\r\n"
                 "$vanduRoot = Split-Path -Parent $PSScriptRoot\r\n"
                 "$destRoot = Join-Path $vanduRoot '%s'\r\n"
                 "$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'\r\n"
                 "$dest = Join-Path $destRoot $stamp\r\n"
                 "New-Item -ItemType Directory -Force -Path $dest | "
                 "Out-Null\r\n"
                 "$copied = 0\r\n"
                 "foreach ($name in $files) {\r\n"
                 "  $from = Join-Path $src $name\r\n"
                 "  if (Test-Path -LiteralPath $from -PathType Leaf) {\r\n"
                 "    Copy-Item -LiteralPath $from -Destination $dest "
                 "-ErrorAction Stop\r\n"
                 "    $copied++\r\n"
                 "  }\r\n"
                 "}\r\n"
                 "\"Chill Vandu backup demo: $copied file(s) copied from "
                 "$src at $(Get-Date -Format o)\" | Out-File -LiteralPath "
                 "(Join-Path $dest 'backup.log') -Encoding ascii\r\n",
                 m->source_dir, files_array, relative)) {
        return false;
    }

    *out_len = off;
    return true;
}

static bool write_backup_helpers(void) {
    if (!ensure_directory("/chill_vandu") ||
        !ensure_directory("/chill_vandu/host")) {
        logging_log('E', "Cannot create /chill_vandu/host on microSD");
        return false;
    }

    static char ps1[3072];
    size_t ps1_len = 0;
    if (!build_backup_ps1(ps1, sizeof(ps1), &ps1_len)) {
        return false;
    }
    static const char cmd[] =
        "@echo off\r\n"
        "powershell.exe -NoProfile -ExecutionPolicy Bypass -File "
        "\"%~dp0backup-demo.ps1\"\r\n";

    if (!write_file("/chill_vandu/host/backup-demo.ps1", ps1, ps1_len) ||
        !write_file("/chill_vandu/host/backup-demo.cmd", cmd,
                    sizeof(cmd) - 1)) {
        logging_log('E', "Cannot write backup helper scripts to microSD");
        return false;
    }
    return true;
}

static bool build_copy_pdfs_ps1(char *out, size_t cap, size_t *out_len) {
    size_t off = 0;
    if (!appendf(
            out, cap, &off,
            "# Generated by Chill Vandu Rev 2.0 firmware.\r\n"
            "# Copy every PDF under the Windows Documents folder to the\n"
            "# microSD card, then open the source and destination folders.\r\n"
            "$ErrorActionPreference = 'Stop'\r\n"
            "$src = [Environment]::GetFolderPath('MyDocuments')\r\n"
            "$vanduRoot = Split-Path -Parent $PSScriptRoot\r\n"
            "$destRoot = Join-Path $vanduRoot 'backups'\r\n"
            "$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'\r\n"
            "$dest = Join-Path $destRoot ('pdfs-' + $stamp)\r\n"
            "New-Item -ItemType Directory -Force -Path $dest | Out-Null\r\n"
            "Start-Process explorer.exe $src\r\n"
            "$copied = 0\r\n"
            "Get-ChildItem -LiteralPath $src -Filter '*.pdf' -File "
            "-Recurse -ErrorAction SilentlyContinue | ForEach-Object {\r\n"
            "  Copy-Item -LiteralPath $_.FullName -Destination $dest "
            "-ErrorAction Stop\r\n"
            "  $copied++\r\n"
            "}\r\n"
            "\"Chill Vandu: copied $copied PDF(s) from $src at "
            "$(Get-Date -Format o)\" | Out-File -LiteralPath "
            "(Join-Path $dest 'copy.log') -Encoding ascii\r\n"
            "Start-Process explorer.exe $dest\r\n")) {
        return false;
    }
    *out_len = off;
    return true;
}

static bool build_copy_pdfs_sh(char *out, size_t cap, size_t *out_len) {
    size_t off = 0;
    if (!appendf(
            out, cap, &off,
            "#!/bin/sh\n"
            "src=\"$(xdg-user-dir DOCUMENTS 2>/dev/null)\"\n"
            "[ -n \"$src\" ] || src=\"$HOME/Documents\"\n"
            "here=$(CDPATH= cd -- \"$(dirname -- \"$0\")\" && pwd)\n"
            "root=$(dirname \"$here\")\n"
            "dest=\"$root/backups/pdfs-$(date -Iseconds | tr ':' '-')\"\n"
            "mkdir -p \"$dest\"\n"
            "xdg-open \"$src\" >/dev/null 2>&1 &\n"
            "find \"$src\" -type f -iname '*.pdf' "
            "-exec cp -- {} \"$dest/\" \\; 2>/dev/null\n"
            "{\n"
            "  echo \"Chill Vandu: copied PDF(s) from $src at "
            "$(date -Iseconds)\"\n"
            "  find \"$dest\" -maxdepth 1 -type f -iname '*.pdf' | "
            "while IFS= read -r f; do basename \"$f\"; done\n"
            "} > \"$dest/copy.log\"\n"
            "xdg-open \"$dest\" >/dev/null 2>&1 &\n")) {
        return false;
    }
    *out_len = off;
    return true;
}

static bool write_copy_pdfs_helpers(void) {
    if (!ensure_directory("/chill_vandu") ||
        !ensure_directory("/chill_vandu/host")) {
        logging_log('E', "Cannot create /chill_vandu/host on microSD");
        return false;
    }

    if (g_config.system.host_os == HOST_OS_WINDOWS) {
        static char ps1[3072];
        size_t ps1_len = 0;
        if (!build_copy_pdfs_ps1(ps1, sizeof(ps1), &ps1_len)) {
            return false;
        }
        static const char cmd[] =
            "@echo off\r\n"
            "powershell.exe -NoProfile -ExecutionPolicy Bypass -File "
            "\"%~dp0copy-pdfs.ps1\"\r\n";
        return write_file("/chill_vandu/host/copy-pdfs.ps1", ps1, ps1_len) &&
               write_file("/chill_vandu/host/copy-pdfs.cmd", cmd,
                          sizeof(cmd) - 1);
    }

    if (g_config.system.host_os == HOST_OS_LINUX) {
        static char sh[3072];
        size_t sh_len = 0;
        if (!build_copy_pdfs_sh(sh, sizeof(sh), &sh_len)) {
            return false;
        }
        return write_file("/chill_vandu/host/copy-pdfs.sh", sh, sh_len);
    }

    logging_log('E', "copy_pdfs supports Windows and Linux hosts");
    return false;
}

static void set_stage(m2_state_t state, bool started, uint32_t now_ms) {
    s_state = state;
    s_stage_started = started;
    s_stage_ms = now_ms;
}

static bool build_browser_steps(bool type_message) {
    const mode2_config_t *m = &g_config.mode2;
    size_t n = 0;

    if (type_message && !m->open_browser) {
        return false;
    }

    if (g_config.system.host_os == HOST_OS_WINDOWS) {
        if (m->open_browser) {
            s_steps[n++] = (hid_step_t){
                .type = HID_STEP_KEY,
                .modifier = KEYBOARD_MODIFIER_LEFTGUI,
                .keycode = HID_KEY_R};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = MODE2_LAUNCH_WAIT_MS};
        }
        s_steps[n++] =
            (hid_step_t){.type = HID_STEP_TEXT, .text = m->url};
        if (m->open_browser) {
            s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                        .keycode = HID_KEY_ENTER};
        }
        if (type_message) {
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = m->open_delay_ms};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                        .text = m->message};
            if (m->press_enter) {
                s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                            .keycode = HID_KEY_ENTER};
            }
        }
    } else if (g_config.system.host_os == HOST_OS_MACOS) {
        if (m->open_browser) {
            s_steps[n++] = (hid_step_t){
                .type = HID_STEP_KEY,
                .modifier = KEYBOARD_MODIFIER_LEFTGUI,
                .keycode = HID_KEY_SPACE};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = MODE2_LAUNCH_WAIT_MS};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                        .text = "Safari"};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                        .keycode = HID_KEY_ENTER};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = m->open_delay_ms};
            s_steps[n++] = (hid_step_t){
                .type = HID_STEP_KEY,
                .modifier = KEYBOARD_MODIFIER_LEFTGUI,
                .keycode = HID_KEY_L};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = 200u};
        }
        s_steps[n++] =
            (hid_step_t){.type = HID_STEP_TEXT, .text = m->url};
        if (m->open_browser) {
            s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                        .keycode = HID_KEY_ENTER};
        }
        if (type_message) {
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = m->open_delay_ms};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                        .text = m->message};
            if (m->press_enter) {
                s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                            .keycode = HID_KEY_ENTER};
            }
        }
    } else {
        // Linux: xdg-open is the standard portable URL handler.  The URL is
        // double-quoted; config validation forbids embedded double quotes,
        // backticks, backslashes and dollar signs.
        if (m->open_browser) {
            const int cmd_len = snprintf(s_runtime_text,
                                         sizeof(s_runtime_text),
                                         "xdg-open \"%s\"", m->url);
            if (cmd_len < 0 || (size_t)cmd_len >= sizeof(s_runtime_text)) {
                return false;
            }
            s_steps[n++] = (hid_step_t){
                .type = HID_STEP_KEY,
                .modifier = KEYBOARD_MODIFIER_LEFTALT,
                .keycode = HID_KEY_F2};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = MODE2_LAUNCH_WAIT_MS};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                        .text = s_runtime_text};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                        .keycode = HID_KEY_ENTER};
            s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                        .wait_ms = m->open_delay_ms};
        } else {
            s_steps[n++] =
                (hid_step_t){.type = HID_STEP_TEXT, .text = m->url};
        }
        if (type_message) {
            s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                        .text = m->message};
            if (m->press_enter) {
                s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                            .keycode = HID_KEY_ENTER};
            }
        }
    }

    s_step_count = n;
    return n > 0;
}

static bool build_backup_steps(void) {
    size_t n = 0;
    s_steps[n++] = (hid_step_t){
        .type = HID_STEP_KEY,
        .modifier = KEYBOARD_MODIFIER_LEFTGUI,
        .keycode = HID_KEY_R};
    s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                .wait_ms = MODE2_LAUNCH_WAIT_MS};
    s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT, .text = s_backup_cmd};
    s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                .keycode = HID_KEY_ENTER};
    s_step_count = n;
    return true;
}

static bool build_copy_pdfs_steps(void) {
    size_t n = 0;
    if (g_config.system.host_os == HOST_OS_WINDOWS) {
        s_steps[n++] = (hid_step_t){
            .type = HID_STEP_KEY,
            .modifier = KEYBOARD_MODIFIER_LEFTGUI,
            .keycode = HID_KEY_R};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                    .wait_ms = MODE2_LAUNCH_WAIT_MS};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                    .text = s_copy_pdfs_cmd};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                    .keycode = HID_KEY_ENTER};
    } else if (g_config.system.host_os == HOST_OS_LINUX) {
        s_steps[n++] = (hid_step_t){
            .type = HID_STEP_KEY,
            .modifier = KEYBOARD_MODIFIER_LEFTALT,
            .keycode = HID_KEY_F2};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                    .wait_ms = MODE2_LAUNCH_WAIT_MS};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                    .text = s_copy_pdfs_linux_cmd};
        s_steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                    .keycode = HID_KEY_ENTER};
    } else {
        return false;
    }
    s_step_count = n;
    return true;
}

static void backup_cleanup(void) {
    if (!s_backup) {
        return;
    }
    hid_player_abort(&s_player);
    storage_msc_end();
    usb_set_msc_present(false);
    (void)storage_refresh();
    s_backup = false;
}

static bool backup_prepare(void) {
    const mode2_config_t *m = &g_config.mode2;
    if (g_config.system.host_os != HOST_OS_WINDOWS) {
        logging_log('E', "backup_demo currently requires HOST_OS=windows");
        return false;
    }
    if (!m->authorized) {
        logging_log('E',
                    "backup_demo refused: set AUTHORIZED=1 only in an "
                    "authorized test environment");
        return false;
    }
    if (!valid_windows_abs_dir(m->source_dir)) {
        logging_log('E', "backup_demo SOURCE_DIR must be an absolute Windows "
                         "directory");
        return false;
    }

    // Prefer the microSD card.  This also handles a card inserted shortly
    // before the user armed the mode.
    (void)storage_refresh();
    if (storage_backend() != STORAGE_BACKEND_SD || !storage_fs_ready()) {
        logging_log('E', "backup_demo needs a mounted microSD card");
        return false;
    }
    if (!write_backup_helpers()) {
        return false;
    }
    if (!build_backup_steps()) {
        logging_log('E', "backup_demo could not build the HID command");
        return false;
    }
    storage_unmount();
    if (!storage_msc_begin(STORAGE_BACKEND_SD)) {
        (void)storage_refresh();
        logging_log('E', "backup_demo could not expose the microSD card");
        return false;
    }
    s_backup = true;
    usb_set_msc_present(true);
    logging_log('I',
                "backup_demo armed; helper scripts on microSD "
                "(/chill_vandu/host/backup-demo.cmd)");
    set_stage(M2_STATE_WAIT_REENUM, false, 0);
    return true;
}

static bool copy_pdfs_prepare(void) {
    const mode2_config_t *m = &g_config.mode2;
    if (g_config.system.host_os != HOST_OS_WINDOWS &&
        g_config.system.host_os != HOST_OS_LINUX) {
        logging_log('E', "copy_pdfs supports Windows and Linux hosts");
        return false;
    }
    if (!m->authorized) {
        logging_log('E',
                    "copy_pdfs refused: set AUTHORIZED=1 only in an "
                    "authorized test environment");
        return false;
    }

    (void)storage_refresh();
    if (storage_backend() != STORAGE_BACKEND_SD || !storage_fs_ready()) {
        logging_log('E', "copy_pdfs needs a mounted microSD card");
        return false;
    }
    if (!write_copy_pdfs_helpers()) {
        logging_log('E', "copy_pdfs could not write helper scripts to SD");
        return false;
    }
    if (!build_copy_pdfs_steps()) {
        logging_log('E', "copy_pdfs could not build the HID command");
        return false;
    }

    storage_unmount();
    if (!storage_msc_begin(STORAGE_BACKEND_SD)) {
        (void)storage_refresh();
        logging_log('E', "copy_pdfs could not expose the microSD card");
        return false;
    }
    s_backup = true;
    usb_set_msc_present(true);
    logging_log('I',
                "copy_pdfs armed; helpers on microSD "
                "(/chill_vandu/host/copy-pdfs.*)");
    set_stage(M2_STATE_WAIT_REENUM, false, 0);
    return true;
}

bool mode2_start(void) {
    const mode2_config_t *m = &g_config.mode2;
    if (!m->enabled) {
        logging_log('W', "Mode 2 is disabled by configuration");
        return false;
    }
    s_backup = false;
    s_usb_lost = false;
    s_usb_lost_ms = 0;
    s_stage_started = false;
    s_stage_ms = 0;

    if (m->action == MODE2_ACTION_BACKUP_DEMO) {
        if (!backup_prepare()) {
            return false;
        }
        s_running = true;
        s_state = M2_STATE_WAIT_REENUM;
        return true;
    }

    if (m->action == MODE2_ACTION_COPY_PDFS) {
        if (!copy_pdfs_prepare()) {
            return false;
        }
        s_running = true;
        s_state = M2_STATE_WAIT_REENUM;
        return true;
    }

    const bool browser_type = (m->action == MODE2_ACTION_BROWSER_TYPE);
    if (browser_type && !m->open_browser) {
        logging_log('E', "browser_type requires OPEN_BROWSER=1");
        return false;
    }
    if (!build_browser_steps(browser_type)) {
        logging_log('E', "Mode 2 could not build the browser payload");
        return false;
    }
    hid_player_start(&s_player, s_steps, s_step_count, m->delay_ms);
    s_running = true;
    s_backup = false;
    s_state = M2_STATE_RICKROLL;
    if (browser_type) {
        logging_log('I', "Mode 2 armed: browser typing (%s)",
                    m->press_enter ? "press Enter" : "leave in box");
    } else {
        logging_log('I', "Mode 2 armed: browser demo (%s)",
                    m->open_browser ? "open browser" : "type URL");
    }
    return true;
}

static action_result_t finish_backup(bool ok, const char *why) {
    backup_cleanup();
    s_running = false;
    s_state = M2_STATE_IDLE;
    if (ok) {
        logging_log('I', "backup_demo window complete");
        return ACTION_RESULT_DONE;
    }
    logging_log('W', "backup_demo aborted: %s", why);
    return ACTION_RESULT_FAILED;
}

static action_result_t finish_rickroll(bool ok) {
    s_running = false;
    s_state = M2_STATE_IDLE;
    if (ok) {
        logging_log('I', "Mode 2 browser payload complete");
        return ACTION_RESULT_DONE;
    }
    logging_log('E', "Mode 2 failed: unsupported character or HID error");
    return ACTION_RESULT_FAILED;
}

action_result_t mode2_task(uint32_t now_ms) {
    if (!s_running) {
        return ACTION_RESULT_DONE;
    }

    if (s_state == M2_STATE_RICKROLL) {
        if (!usb_is_mounted()) {
            if (!s_usb_lost) {
                s_usb_lost = true;
                s_usb_lost_ms = now_ms;
            } else if ((now_ms - s_usb_lost_ms) >=
                       MODE2_USB_LOSS_TIMEOUT_MS) {
                hid_player_abort(&s_player);
                return finish_rickroll(false);
            }
        } else {
            s_usb_lost = false;
        }
        if (hid_player_task(&s_player, now_ms)) {
            return finish_rickroll(!s_player.failed);
        }
        return ACTION_RESULT_RUNNING;
    }

    // ---- backup_demo state machine ----
    if (!s_stage_started) {
        s_stage_started = true;
        s_stage_ms = now_ms;
    }

    switch (s_state) {
        case M2_STATE_WAIT_REENUM:
            if (!storage_msc_media_ready()) {
                return finish_backup(false, "microSD medium unavailable");
            }
            if (!usb_reenumeration_busy() && usb_is_mounted()) {
                set_stage(M2_STATE_WAIT_MOUNT_DELAY, true, now_ms);
                logging_log('I', "USB re-enumerated; waiting for host mount");
            } else if ((now_ms - s_stage_ms) >= MODE2_REENUM_TIMEOUT_MS) {
                return finish_backup(false, "USB did not re-enumerate");
            }
            break;

        case M2_STATE_WAIT_MOUNT_DELAY:
            if (!storage_msc_media_ready()) {
                return finish_backup(false, "microSD medium unavailable");
            }
            if (!usb_is_mounted()) {
                if (!s_usb_lost) {
                    s_usb_lost = true;
                    s_usb_lost_ms = now_ms;
                } else if ((now_ms - s_usb_lost_ms) >=
                           MODE2_USB_LOSS_TIMEOUT_MS) {
                    return finish_backup(false, "USB disconnected");
                }
            } else {
                s_usb_lost = false;
            }
    if ((now_ms - s_stage_ms) >=
                    g_config.system.msc_mount_delay_ms &&
                hid_keyboard_ready()) {
                hid_player_start(&s_player, s_steps, s_step_count,
                                 g_config.mode2.delay_ms);
                set_stage(M2_STATE_BACKUP_CMD, true, now_ms);
                logging_log('I', "Typing backup helper command");
            } else if ((now_ms - s_stage_ms) >= MODE2_REENUM_TIMEOUT_MS) {
                return finish_backup(false, "HID endpoint did not become ready");
            }
            break;

        case M2_STATE_BACKUP_CMD:
            if (!storage_msc_media_ready()) {
                return finish_backup(false, "microSD medium unavailable");
            }
            if (!usb_is_mounted()) {
                if (!s_usb_lost) {
                    s_usb_lost = true;
                    s_usb_lost_ms = now_ms;
                } else if ((now_ms - s_usb_lost_ms) >=
                           MODE2_USB_LOSS_TIMEOUT_MS) {
                    return finish_backup(false, "USB disconnected");
                }
            } else {
                s_usb_lost = false;
            }
            if (hid_player_task(&s_player, now_ms)) {
                if (s_player.failed) {
                    return finish_backup(false, "HID typing failed");
                }
                set_stage(M2_STATE_BACKUP_WINDOW, true, now_ms);
                logging_log('I', "Helper command typed; host backup window "
                                 "open for %lu ms",
                            (unsigned long)g_config.system.backup_window_ms);
            }
            break;

        case M2_STATE_BACKUP_WINDOW:
            if (!storage_msc_media_ready()) {
                return finish_backup(false, "microSD medium unavailable");
            }
            if (!usb_is_mounted()) {
                if (!s_usb_lost) {
                    s_usb_lost = true;
                    s_usb_lost_ms = now_ms;
                } else if ((now_ms - s_usb_lost_ms) >=
                           MODE2_USB_LOSS_TIMEOUT_MS) {
                    return finish_backup(false, "USB disconnected");
                }
            } else {
                s_usb_lost = false;
            }
            if ((now_ms - s_stage_ms) >=
                g_config.system.backup_window_ms) {
                return finish_backup(true, NULL);
            }
            break;

        default:
            return finish_backup(false, "internal state error");
    }
    return ACTION_RESULT_RUNNING;
}

void mode2_cancel(void) {
    if (!s_running) {
        return;
    }
    hid_player_abort(&s_player);
    if (s_backup) {
        (void)finish_backup(false, "cancelled by user");
    } else {
        (void)finish_rickroll(false);
    }
}
