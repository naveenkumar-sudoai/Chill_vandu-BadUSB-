/*
 * Host-side tests for the Chill Vandu configuration parser, default-file
 * seeding and FatFs save/reload behavior.  The RP2040 hardware layer is
 * replaced with a 1 MiB RAM disk.  Run with tests/run_config_host_test.sh.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"

#include "config/config.h"
#include "storage/storage.h"

#define RAM_SECTORS 2048u
#define RAM_SECTOR_SIZE 512u

static uint8_t s_ramdisk[RAM_SECTORS * RAM_SECTOR_SIZE];
static bool s_storage_ready;

// ---- storage.h stubs required by config.c ----
bool storage_fs_ready(void) {
    return s_storage_ready;
}

const char *storage_fs_prefix(void) {
    return s_storage_ready ? "0:" : NULL;
}

// ---- Tiny RAM disk for FatFs ----
DSTATUS disk_status(BYTE pdrv) {
    return pdrv == 0 ? 0 : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE pdrv) {
    return pdrv == 0 ? 0 : STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || buff == NULL || count == 0 ||
        (uint64_t)sector + count > RAM_SECTORS) {
        return RES_PARERR;
    }
    memcpy(buff, &s_ramdisk[sector * RAM_SECTOR_SIZE],
           (size_t)count * RAM_SECTOR_SIZE);
    return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || buff == NULL || count == 0 ||
        (uint64_t)sector + count > RAM_SECTORS) {
        return RES_PARERR;
    }
    memcpy(&s_ramdisk[sector * RAM_SECTOR_SIZE], buff,
           (size_t)count * RAM_SECTOR_SIZE);
    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv != 0) {
        return RES_PARERR;
    }
    switch (cmd) {
        case CTRL_SYNC:
            return RES_OK;
        case GET_SECTOR_COUNT:
            *(LBA_t *)buff = RAM_SECTORS;
            return RES_OK;
        case GET_SECTOR_SIZE:
            *(WORD *)buff = RAM_SECTOR_SIZE;
            return RES_OK;
        case GET_BLOCK_SIZE:
            *(DWORD *)buff = 1;
            return RES_OK;
        default:
            return RES_PARERR;
    }
}

// ---- helpers ----

static void require(bool condition, const char *what) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        assert(condition);
    }
}

static void write_text(const char *path, const char *text) {
    FIL file;
    UINT written = 0;
    const UINT len = (UINT)strlen(text);
    require(f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE) == FR_OK,
            "open for test write");
    require(f_write(&file, text, len, &written) == FR_OK && written == len,
            "write test file");
    require(f_close(&file) == FR_OK, "close test file");
}

static void remove_file(const char *path) {
    require(f_unlink(path) == FR_OK, "unlink test file");
}

static bool file_exists(const char *path) {
    FILINFO info;
    return f_stat(path, &info) == FR_OK;
}

static void test_defaults_and_seed(void) {
    config_init();
    require(config_get()->mode1.enabled == true, "mode1 default enabled");
    require(strcmp(config_get()->mode1.message, "You are hacked!") == 0,
            "mode1 default message");
    require(config_get()->mode2.action == MODE2_ACTION_RICKROLL,
            "mode2 default action");
    require(strcmp(config_get()->mode2.message, "Hello from Chill Vandu") == 0,
            "mode2 default message");
    require(config_get()->mode2.press_enter == true,
            "mode2 default press-enter");
    require(config_get()->system.host_os == HOST_OS_WINDOWS,
            "system default host OS");

    require(config_seed_missing(), "seed missing defaults");
    require(g_config_status.created_defaults,
            "seed reports created defaults");
    require(file_exists("0:/chill_vandu/config/mode1.txt"),
            "mode1.txt created");
    require(file_exists("0:/chill_vandu/config/mode2.txt"),
            "mode2.txt created");
    require(file_exists("0:/chill_vandu/config/system.txt"),
            "system.txt created");
    require(file_exists("0:/chill_vandu/backups"),
            "/chill_vandu/backups created");
    require(file_exists("0:/chill_vandu/logs"), "/chill_vandu/logs created");

    require(config_load_all(), "load freshly seeded defaults");
    require(!g_config_status.mode1_invalid &&
                !g_config_status.mode2_invalid &&
                !g_config_status.system_invalid,
            "seeded files validate");

    // A second seed must not report a new creation.
    config_status_reset();
    require(config_seed_missing(), "second seed succeeds");
    require(!g_config_status.created_defaults,
            "second seed does not recreate files");
}

static void test_apply_and_save(void) {
    require(config_apply(CONFIG_SECTION_MODE1, "MESSAGE",
                         "Config test 42!", NULL, 0),
            "apply MODE1 MESSAGE");
    require(config_apply(CONFIG_SECTION_MODE1, "DELAY", "25", NULL, 0),
            "apply MODE1 DELAY alias");
    require(config_apply(CONFIG_SECTION_MODE1, "OPEN_EDITOR", "0", NULL, 0),
            "apply MODE1 OPEN_EDITOR");
    require(config_apply(CONFIG_SECTION_MODE2, "URL",
                         "https://example.com/#fragment", NULL, 0),
            "apply MODE2 URL with fragment");
    require(config_apply(CONFIG_SECTION_MODE2, "FILES",
                         " test1.txt , second file.txt ", NULL, 0),
            "apply normalized FILES list");
    require(config_apply(CONFIG_SECTION_MODE2, "ACTION", "browser_type",
                         NULL, 0),
            "apply MODE2 browser_type");
    require(config_apply(CONFIG_SECTION_MODE2, "MESSAGE", "Chat test", NULL,
                         0),
            "apply MODE2 MESSAGE");
    require(config_apply(CONFIG_SECTION_MODE2, "PRESS_ENTER", "0", NULL, 0),
            "apply MODE2 PRESS_ENTER");
    require(strcmp(config_get()->mode2.files, "test1.txt,second file.txt") == 0,
            "FILES list normalized");
    require(config_apply(CONFIG_SECTION_SYSTEM, "HOST_OS", "macos", NULL, 0),
            "apply HOST_OS");

    require(config_save_all(), "save all config files");

    // Change RAM and reload from disk.
    require(config_apply(CONFIG_SECTION_MODE1, "MESSAGE", "stale", NULL, 0),
            "apply stale RAM value");
    require(config_load_all(), "reload from saved files");
    require(strcmp(config_get()->mode1.message, "Config test 42!") == 0,
            "MODE1 message persisted");
    require(config_get()->mode1.delay_ms == 25,
            "MODE1 delay persisted");
    require(config_get()->mode1.open_editor == false,
            "MODE1 OPEN_EDITOR persisted");
    require(strcmp(config_get()->mode2.url,
                   "https://example.com/#fragment") == 0,
            "MODE2 URL persisted");
    require(strcmp(config_get()->mode2.files,
                   "test1.txt,second file.txt") == 0,
            "MODE2 FILES persisted normalized");
    require(config_get()->mode2.action == MODE2_ACTION_BROWSER_TYPE,
            "MODE2 browser_type persisted");
    require(strcmp(config_get()->mode2.message, "Chat test") == 0,
            "MODE2 MESSAGE persisted");
    require(config_get()->mode2.press_enter == false,
            "MODE2 PRESS_ENTER persisted");
    require(config_get()->system.host_os == HOST_OS_MACOS,
            "SYSTEM HOST_OS persisted");
}

static void test_strict_values(void) {
    require(!config_apply(CONFIG_SECTION_MODE1, "DELAY_MS", "0", NULL, 0),
            "reject zero delay");
    require(!config_apply(CONFIG_SECTION_MODE1, "ENABLED", "yes", NULL, 0),
            "reject non-0/1 boolean");
    require(!config_apply(CONFIG_SECTION_MODE2, "URL", "ftp://example.com",
                          NULL, 0),
            "reject non-http URL");
    require(!config_apply(CONFIG_SECTION_MODE2, "URL",
                          "https://example.com/\"quote", NULL, 0),
            "reject unsafe URL quote");
    require(!config_apply(CONFIG_SECTION_MODE2, "FILES", "a.txt,../b.txt",
                          NULL, 0),
            "reject traversal in FILES");
    require(!config_apply(CONFIG_SECTION_MODE2, "DEST_DIR",
                          "/tmp/not-vandu", NULL, 0),
            "reject DEST_DIR outside /chill_vandu");
    require(!config_apply(CONFIG_SECTION_MODE2, "ACTION", "shell", NULL, 0),
            "reject unknown ACTION");
    require(!config_apply(CONFIG_SECTION_MODE1, "NOPE", "1", NULL, 0),
            "reject unknown key");
}

static void test_file_syntax_and_fallback(void) {
    write_text("0:/chill_vandu/config/mode1.txt",
               "# comment\r\n"
               "  MSG = From file alias  \r\n"
               "DELAY=7\r\n"
               "ENABLED=1\r\n"
               "OPEN_EDITOR=0\r\n"
               "OPEN_DELAY_MS=900\r\n");
    write_text("0:/chill_vandu/config/mode2.txt",
               "# backup demo with normalized list\r\n"
               "ACTION=backup_demo # inline comment\r\n"
               "AUTHORIZED=1\r\n"
               "FILES=test1.txt, test2.txt\r\n"
               "SOURCE_DIR=C:\\TestDocs\r\n"
               "DEST_DIR=/chill_vandu/backups\r\n"
               "URL=https://example.com/ # keep the # inside a URL? no\r\n"
               "URL=https://example.com/#fragment\r\n");

    require(config_load_all(), "load aliases, CRLF and inline comments");
    require(strcmp(config_get()->mode1.message, "From file alias") == 0,
            "MSG alias and spaces around =");
    require(config_get()->mode1.delay_ms == 7,
            "DELAY alias");
    require(config_get()->mode2.action == MODE2_ACTION_BACKUP_DEMO,
            "backup_demo action");
    require(strcmp(config_get()->mode2.files, "test1.txt,test2.txt") == 0,
            "spaces after commas normalized");
    // The URL line with "# keep" is a comment that strips everything after
    // the first whitespace-preceded '#', so the final URL has the fragment.
    require(strcmp(config_get()->mode2.url,
                   "https://example.com/#fragment") == 0,
            "URL preserves # not preceded by whitespace");

    // Invalid mode2 must revert only mode2 to defaults.
    write_text("0:/chill_vandu/config/mode2.txt",
               "ENABLED=1\r\n"
               "UNKNOWN_KEY=1\r\n"
               "ACTION=rickroll\r\n");
    require(!config_load_all(), "invalid mode2 is reported");
    require(g_config_status.mode2_invalid, "mode2 invalid flag");
    require(config_get()->mode2.action == MODE2_ACTION_RICKROLL,
            "invalid mode2 falls back to defaults");
    require(g_config_status.mode1_invalid == false,
            "mode1 remains valid");
    require(strcmp(config_get()->mode1.message, "From file alias") == 0,
            "valid mode1 survives mode2 failure");

    // Missing mode1 falls back, then seeding recreates it.
    remove_file("0:/chill_vandu/config/mode1.txt");
    require(!config_load_all(), "missing mode1 is reported");
    require(g_config_status.mode1_missing, "mode1 missing flag");
    require(strcmp(config_get()->mode1.message, "You are hacked!") == 0,
            "missing mode1 falls back to default");
    config_status_reset();
    require(config_seed_missing(), "reseed missing mode1");
    require(g_config_status.created_defaults,
            "reseed reports default creation");
    require(file_exists("0:/chill_vandu/config/mode1.txt"),
            "mode1.txt recreated");
    // mode2.txt is still the deliberately-invalid file from above, so the
    // reload must still report that failure while mode1 is valid again.
    require(!config_load_all(), "invalid mode2 is still reported");
    require(!g_config_status.mode1_missing &&
                !g_config_status.mode1_invalid,
            "mode1 is valid after reseed");
    remove_file("0:/chill_vandu/config/mode2.txt");
    config_status_reset();
    require(config_seed_missing(), "reseed missing mode2");
    require(config_load_all(), "reload after both files are valid");
}

static void test_metadata() {
    config_init();
    require(config_apply(CONFIG_SECTION_MODE2, "ACTION", "backup_demo",
                         NULL, 0),
            "mode2 backup_demo accepted in RAM");
    require(config_apply(CONFIG_SECTION_MODE2, "ACTION", "copy_pdfs",
                         NULL, 0),
            "mode2 copy_pdfs accepted in RAM");
    require(config_apply(CONFIG_SECTION_MODE2, "AUTHORIZED", "1", NULL, 0),
            "mode2 AUTHORIZED accepted");
    require(config_apply(CONFIG_SECTION_SYSTEM, "HOST_OS", "windows", NULL, 0),
            "HOST_OS windows accepted");
}

int main(void) {
    memset(s_ramdisk, 0, sizeof(s_ramdisk));

    static uint8_t work[4096];
    MKFS_PARM opt = {
        .fmt = FM_FAT | FM_SFD,
        .n_fat = 1,
        .align = 0,
        .n_root = 0,
        .au_size = 0,
    };
    require(f_mkfs("0:", &opt, work, sizeof(work)) == FR_OK,
            "format RAM disk");

    FATFS fs;
    require(f_mount(&fs, "0:", 1) == FR_OK, "mount RAM disk");
    s_storage_ready = true;

    test_defaults_and_seed();
    test_apply_and_save();
    test_strict_values();
    test_file_syntax_and_fallback();
    test_metadata();

    printf("config host tests: PASS\n");
    return 0;
}
