/*
 * Storage manager for Chill Vandu Rev 2.0.
 *
 * Primary volume: microSD (FatFs drive 0, PIO SPI).
 * Fallback volume: a reserved 4 MiB region of the onboard 16 MiB QSPI flash
 *                  (FatFs drive 1).  It is formatted once by the firmware if
 *                  it does not contain a filesystem.
 *
 * FatFs and TinyUSB MSC never access the same volume concurrently: mode code
 * must call storage_unmount() before storage_msc_begin(), and storage_task()
 * suspends hot-plug processing while the MSC volume is exposed.
 */

#ifndef CHILL_VANDU_STORAGE_H
#define CHILL_VANDU_STORAGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define STORAGE_FLASH_FALLBACK_OFFSET   (12u * 1024u * 1024u)
#define STORAGE_FLASH_FALLBACK_SIZE     (4u * 1024u * 1024u)
#define STORAGE_FLASH_FALLBACK_SECTORS  (STORAGE_FLASH_FALLBACK_SIZE / 512u)

typedef enum {
    STORAGE_BACKEND_NONE = 0,
    STORAGE_BACKEND_SD,
    STORAGE_BACKEND_FLASH,
} storage_backend_t;

// ---- Boot / hot-plug / filesystem ----------------------------------------

// Initialize low-level storage and mount the best available volume.
void storage_init(void);

// Process card-detect debounce and retry failed SD mounts.  Must be called
// regularly while the MSC volume is not exposed.
void storage_task(void);

// Re-evaluate the SD card and mount SD (preferred) or the QSPI fallback.
// Does nothing while the MSC volume is exposed; the caller must not hold an
// open FatFs file across this call.
bool storage_refresh(void);

// Unmount the current FatFs volume.  The selected backend remains recorded
// so storage_msc_begin() can expose the same media.
void storage_unmount(void);

bool storage_fs_ready(void);
storage_backend_t storage_backend(void);

// "0:" for microSD or "1:" for QSPI fallback, or NULL if no volume is ready.
const char *storage_fs_prefix(void);

// True when a new mount/selection has occurred since the last call.  The
// application uses this to reload configuration and refresh the LED warning.
bool storage_take_mount_event(void);

// True when the QSPI fallback is current because the SD card is absent or
// could not be mounted.
bool storage_using_fallback(void);

// ---- USB Mass Storage bridge ---------------------------------------------

// Expose the selected backend.  storage_unmount() must have been called.
bool storage_msc_begin(storage_backend_t backend);
void storage_msc_end(void);
bool storage_msc_active(void);
bool storage_msc_media_ready(void);
uint32_t storage_msc_sector_count(void);

// TinyUSB MSC READ10/WRITE10 bridge.  Supports the normal full-sector case
// and partial-sector callbacks (offset + length <= 512).
bool storage_msc_read(uint32_t lba, uint32_t offset, void *buffer,
                      uint32_t length);
bool storage_msc_write(uint32_t lba, uint32_t offset, const void *buffer,
                       uint32_t length);

// Flush the QSPI write cache (used by the MSC WRITE10-complete callback and
// before resetting/unmounting).  No-op for the SD backend.
void storage_msc_flush(void);

// ---- Internal bridge used by diskio.c ------------------------------------

bool storage_flash_read_sectors(uint32_t lba, uint32_t count, void *buffer);
bool storage_flash_write_sectors(uint32_t lba, uint32_t count,
                                 const void *buffer);
void storage_flash_sync(void);
uint32_t storage_flash_sector_count(void);

#ifdef __cplusplus
}
#endif

#endif
