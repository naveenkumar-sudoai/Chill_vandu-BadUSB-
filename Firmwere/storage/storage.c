#include "storage/storage.h"

#include <string.h>

#include "ff.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#ifdef CHILL_VANDU_SD_DIAG
#include "logging/logging.h"
#endif

#include "storage/sd_card.h"
#include "storage/storage_flash.h"

#define SD_CD_DEBOUNCE_MS     250u
#define SD_FAULT_RETRY_MS     2000u
#define SD_MOUNT_RETRY_MS     5000u

static FATFS s_fs_sd;
static FATFS s_fs_flash;

static storage_backend_t s_backend = STORAGE_BACKEND_NONE;
static bool s_fs_ready;
static bool s_mount_event;

static bool s_msc_active;
static bool s_msc_ready;
static bool s_msc_media_lost;
static storage_backend_t s_msc_backend = STORAGE_BACKEND_NONE;
static uint32_t s_msc_sectors;

static bool s_last_raw_present;
static bool s_stable_present;
static bool s_sd_mount_failed;
static uint32_t s_raw_changed_ms;
static uint32_t s_last_retry_ms;

static uint8_t s_msc_scratch[512];

static void storage_task_msc_media(void);

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

static bool mount_flash_volume(void) {
    FRESULT fr = f_mount(&s_fs_flash, "1:", 1);
    if (fr == FR_OK) {
        return true;
    }

    // A blank/corrupt fallback is formatted once.  The SD card is never
    // auto-formatted; user data on the card must never be destroyed by
    // firmware.
    if (fr == FR_NO_FILESYSTEM) {
        static uint8_t work[4096];
        MKFS_PARM opt = {
            .fmt = FM_FAT | FM_SFD,
            .n_fat = 1,
            .align = 0,
            .n_root = 0,
            .au_size = 0,
        };
        flash_disk_invalidate();
        fr = f_mkfs("1:", &opt, work, sizeof(work));
        flash_disk_sync();
        if (fr != FR_OK) {
            return false;
        }
        fr = f_mount(&s_fs_flash, "1:", 1);
        if (fr == FR_OK) {
            return true;
        }
    }
    return false;
}

void storage_unmount(void) {
    if (s_fs_ready) {
        if (s_backend == STORAGE_BACKEND_SD) {
            (void)f_mount(NULL, "0:", 0);
        } else if (s_backend == STORAGE_BACKEND_FLASH) {
            (void)f_mount(NULL, "1:", 0);
        }
    }
    s_fs_ready = false;

    // FatFs does not flush on unmount; make sure any coalesced QSPI writes
    // are committed.  For the SD backend this is harmless.
    flash_disk_sync();
}

bool storage_refresh(void) {
    if (s_msc_active) {
        return false;
    }

    storage_unmount();
    s_backend = STORAGE_BACKEND_NONE;
    s_last_retry_ms = now_ms();
    s_sd_mount_failed = false;

#ifdef CHILL_VANDU_FORCE_SD
    const bool sd_present = true;
#else
    const bool sd_present = sd_card_present();
#endif
#ifdef CHILL_VANDU_SD_DIAG
    logging_log('I', "SD_DIAG raw_cd=%u try=%u",
                sd_card_present() ? 1u : 0u, sd_present ? 1u : 0u);
#endif
    if (sd_present) {
        const sd_card_result_t sd_result = sd_card_init();
#ifdef CHILL_VANDU_SD_DIAG
        logging_log('I', "SD_DIAG init=%d", (int)sd_result);
#endif
        if (sd_result == SD_CARD_OK) {
            const FRESULT fr = f_mount(&s_fs_sd, "0:", 1);
#ifdef CHILL_VANDU_SD_DIAG
            logging_log('I', "SD_DIAG mount=%u", (unsigned)fr);
#endif
            if (fr == FR_OK) {
                s_backend = STORAGE_BACKEND_SD;
                s_fs_ready = true;
                s_mount_event = true;
                return true;
            }
            sd_card_deinit();
        }
        s_sd_mount_failed = true;
    }

    if (mount_flash_volume()) {
        s_backend = STORAGE_BACKEND_FLASH;
        s_fs_ready = true;
        s_mount_event = true;
        return true;
    }

    s_backend = STORAGE_BACKEND_NONE;
    s_fs_ready = false;
    s_mount_event = true;
    return false;
}

void storage_init(void) {
    flash_disk_init();
    s_backend = STORAGE_BACKEND_NONE;
    s_fs_ready = false;
    s_msc_active = false;
    s_msc_ready = false;
    s_msc_media_lost = false;
    s_mount_event = false;

    const bool raw = sd_card_present();
    s_last_raw_present = raw;
    s_stable_present = raw;
    s_raw_changed_ms = now_ms();

    (void)storage_refresh();
}

void storage_task(void) {
    if (s_msc_active) {
        // The host owns the medium; never mount a FatFs volume behind its
        // back.  We still watch card detect so a removal cannot leave a
        // stale "initialized" state that would be reused after reinsertion.
        storage_task_msc_media();
        return;
    }

    const uint32_t now = now_ms();
    const bool raw = sd_card_present();
    if (raw != s_last_raw_present) {
        s_last_raw_present = raw;
        s_raw_changed_ms = now;
    }

    // Debounce card-detect transitions.
    if (raw != s_stable_present) {
        if ((now - s_raw_changed_ms) >= SD_CD_DEBOUNCE_MS) {
            s_stable_present = raw;
            (void)storage_refresh();
        }
        return;
    }

    // A card that is still seated but lost initialization (I/O error) is
    // retried at a bounded rate.  A successfully remounted card takes over
    // from the fallback on the next attempt.
    if (s_backend == STORAGE_BACKEND_SD && s_stable_present &&
        !sd_card_is_initialized()) {
        if ((now - s_last_retry_ms) >= SD_FAULT_RETRY_MS) {
            (void)storage_refresh();
        }
        return;
    }

    // A present-but-unmountable SD card (for example an unformatted card)
    // leaves the canonical flash fallback active.  Retry occasionally so a
    // card can be fixed while the board remains powered.
    if (s_backend == STORAGE_BACKEND_FLASH && s_stable_present &&
        s_sd_mount_failed) {
        if ((now - s_last_retry_ms) >= SD_MOUNT_RETRY_MS) {
            (void)storage_refresh();
        }
    }
}

bool storage_fs_ready(void) {
    return s_fs_ready;
}

storage_backend_t storage_backend(void) {
    return s_backend;
}

const char *storage_fs_prefix(void) {
    if (!s_fs_ready) {
        return NULL;
    }
    if (s_backend == STORAGE_BACKEND_SD) {
        return "0:";
    }
    if (s_backend == STORAGE_BACKEND_FLASH) {
        return "1:";
    }
    return NULL;
}

bool storage_take_mount_event(void) {
    const bool event = s_mount_event;
    s_mount_event = false;
    return event;
}

bool storage_using_fallback(void) {
    return s_backend == STORAGE_BACKEND_FLASH;
}

bool storage_msc_begin(storage_backend_t backend) {
    if (s_msc_active || s_fs_ready) {
        return false;
    }
    if (backend == STORAGE_BACKEND_SD) {
        if (!sd_card_present() || !sd_card_is_initialized()) {
            return false;
        }
        s_msc_sectors = (uint32_t)sd_card_sector_count();
    } else if (backend == STORAGE_BACKEND_FLASH) {
        flash_disk_sync();
        s_msc_sectors = storage_flash_sector_count();
    } else {
        return false;
    }
    if (s_msc_sectors == 0) {
        return false;
    }
    s_backend = backend;
    s_msc_backend = backend;
    s_msc_ready = true;
    s_msc_media_lost = false;
    s_msc_active = true;
    return true;
}

void storage_msc_end(void) {
    if (!s_msc_active) {
        return;
    }
    if (s_msc_backend == STORAGE_BACKEND_FLASH) {
        flash_disk_sync();
    }
    s_msc_active = false;
    s_msc_ready = false;
    s_msc_media_lost = false;
    s_msc_backend = STORAGE_BACKEND_NONE;
}

bool storage_msc_active(void) {
    return s_msc_active;
}

bool storage_msc_media_ready(void) {
    if (!s_msc_active || !s_msc_ready) {
        return false;
    }
    if (s_msc_backend == STORAGE_BACKEND_SD) {
        if (s_msc_media_lost) {
            return false;
        }
        if (!sd_card_present()) {
            s_msc_media_lost = true;
            return false;
        }
        if (!sd_card_is_initialized()) {
            s_msc_media_lost = true;
            return false;
        }
        return true;
    }
    return s_msc_backend == STORAGE_BACKEND_FLASH;
}

uint32_t storage_msc_sector_count(void) {
    return s_msc_active ? s_msc_sectors : 0;
}

static bool msc_read_sector(uint32_t lba, void *buffer) {
    if (s_msc_backend == STORAGE_BACKEND_SD) {
        return sd_card_read(lba, 1, buffer) == SD_CARD_OK;
    }
    if (s_msc_backend == STORAGE_BACKEND_FLASH) {
        return storage_flash_read_sectors(lba, 1, buffer);
    }
    return false;
}

static bool msc_write_sector(uint32_t lba, const void *buffer) {
    if (s_msc_backend == STORAGE_BACKEND_SD) {
        return sd_card_write(lba, 1, buffer) == SD_CARD_OK;
    }
    if (s_msc_backend == STORAGE_BACKEND_FLASH) {
        return storage_flash_write_sectors(lba, 1, buffer);
    }
    return false;
}

bool storage_msc_read(uint32_t lba, uint32_t offset, void *buffer,
                      uint32_t length) {
    if (!s_msc_active || buffer == NULL || length == 0 ||
        lba >= s_msc_sectors || offset > 512u ||
        length > (512u - offset)) {
        return false;
    }
    if (!storage_msc_media_ready()) {
        return false;
    }
    if (offset == 0 && length == 512u) {
        return msc_read_sector(lba, buffer);
    }
    if (!msc_read_sector(lba, s_msc_scratch)) {
        return false;
    }
    memcpy(buffer, s_msc_scratch + offset, length);
    return true;
}

bool storage_msc_write(uint32_t lba, uint32_t offset, const void *buffer,
                       uint32_t length) {
    if (!s_msc_active || buffer == NULL || length == 0 ||
        lba >= s_msc_sectors || offset > 512u ||
        length > (512u - offset)) {
        return false;
    }
    if (!storage_msc_media_ready()) {
        return false;
    }
    if (offset == 0 && length == 512u) {
        return msc_write_sector(lba, buffer);
    }
    if (!msc_read_sector(lba, s_msc_scratch)) {
        return false;
    }
    memcpy(s_msc_scratch + offset, buffer, length);
    return msc_write_sector(lba, s_msc_scratch);
}

void storage_msc_flush(void) {
    flash_disk_sync();
}

bool storage_flash_read_sectors(uint32_t lba, uint32_t count, void *buffer) {
    return flash_disk_read_sectors(lba, count, buffer);
}

bool storage_flash_write_sectors(uint32_t lba, uint32_t count,
                                 const void *buffer) {
    return flash_disk_write_sectors(lba, count, buffer);
}

void storage_flash_sync(void) {
    flash_disk_sync();
}

static void storage_task_msc_media(void) {
    if (s_msc_backend != STORAGE_BACKEND_SD) {
        return;
    }
    if (!sd_card_present()) {
        s_msc_media_lost = true;
        if (sd_card_is_initialized()) {
            sd_card_deinit();
        }
    } else if (sd_card_is_initialized() == false) {
        // An I/O error invalidated the card; require the user to leave and
        // re-enter the editor so the host never sees a half-valid medium.
        s_msc_media_lost = true;
    }
}

uint32_t storage_flash_sector_count(void) {
    return flash_disk_sector_count();
}
