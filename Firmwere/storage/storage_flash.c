#include "storage/storage_flash.h"

#include <string.h>

#include "hardware/flash.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#include "storage/storage.h"

/*
 * The QSPI fallback volume is a 4 KiB write-back cache over the reserved
 * 4 MiB flash region.  FatFs and USB MSC both issue 512-byte sector writes;
 * erasing a 4 KiB flash sector for every 512-byte write would be both slow
 * and unnecessarily wear-intensive.  The cache coalesces the eight sectors
 * in an erase block and flushes on sync, block switch, or read of another
 * block.
 */

#define QSPI_CFG_BLOCK_SIZE       4096u
#define QSPI_CFG_SECTORS_PER_BLOCK (QSPI_CFG_BLOCK_SIZE / 512u)

_Static_assert((STORAGE_FLASH_FALLBACK_OFFSET % QSPI_CFG_BLOCK_SIZE) == 0,
               "QSPI fallback offset must be 4 KiB aligned");
_Static_assert((STORAGE_FLASH_FALLBACK_SIZE % QSPI_CFG_BLOCK_SIZE) == 0,
               "QSPI fallback size must be a multiple of 4 KiB");
_Static_assert((STORAGE_FLASH_FALLBACK_OFFSET + STORAGE_FLASH_FALLBACK_SIZE) <=
                   (16u * 1024u * 1024u),
               "QSPI fallback region must fit in the 16 MiB flash");

static uint8_t s_cache[QSPI_CFG_BLOCK_SIZE];
static uint32_t s_cache_block;
static bool s_cache_valid;
static bool s_cache_dirty;
static bool s_initialized;

static uint32_t total_sectors(void) {
    return STORAGE_FLASH_FALLBACK_SIZE / 512u;
}

static void cache_flush(void) {
    if (!s_cache_valid || !s_cache_dirty) {
        return;
    }
    const uint32_t offset =
        STORAGE_FLASH_FALLBACK_OFFSET + (s_cache_block * QSPI_CFG_BLOCK_SIZE);

    // XIP is briefly unavailable inside these SDK calls; interrupts are
    // managed by the SDK and the watchdog is fed afterwards.
    flash_range_erase(offset, QSPI_CFG_BLOCK_SIZE);
    flash_range_program(offset, s_cache, QSPI_CFG_BLOCK_SIZE);
    s_cache_dirty = false;
    watchdog_update();
}

static void cache_load(uint32_t block) {
    if (s_cache_valid && s_cache_block == block) {
        return;
    }
    cache_flush();
    const uint32_t address =
        XIP_BASE + STORAGE_FLASH_FALLBACK_OFFSET +
        (block * QSPI_CFG_BLOCK_SIZE);
    memcpy(s_cache, (const void *)address, QSPI_CFG_BLOCK_SIZE);
    s_cache_block = block;
    s_cache_valid = true;
    s_cache_dirty = false;
}

void flash_disk_init(void) {
    s_cache_valid = false;
    s_cache_dirty = false;
    s_cache_block = 0;
    s_initialized = true;
}

void flash_disk_invalidate(void) {
    cache_flush();
    s_cache_valid = false;
    s_cache_dirty = false;
}

uint32_t flash_disk_sector_count(void) {
    return total_sectors();
}

bool flash_disk_read_sectors(uint32_t lba, uint32_t count, void *buffer) {
    if (!s_initialized) {
        flash_disk_init();
    }
    if (buffer == NULL || count == 0 ||
        (uint64_t)lba + count > total_sectors()) {
        return false;
    }

    uint8_t *dst = (uint8_t *)buffer;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t sector = lba + i;
        const uint32_t block = sector / QSPI_CFG_SECTORS_PER_BLOCK;
        const uint32_t offset =
            (sector % QSPI_CFG_SECTORS_PER_BLOCK) * 512u;
        if (s_cache_valid && s_cache_block == block) {
            // A dirty cache block is newer than the flash contents.
            memcpy(dst, s_cache + offset, 512u);
        } else {
            // Make stale writes visible before reading another block.
            cache_flush();
            const uint32_t address =
                XIP_BASE + STORAGE_FLASH_FALLBACK_OFFSET +
                (sector * 512u);
            memcpy(dst, (const void *)address, 512u);
        }
        dst += 512u;
        watchdog_update();
    }
    return true;
}

bool flash_disk_write_sectors(uint32_t lba, uint32_t count,
                              const void *buffer) {
    if (!s_initialized) {
        flash_disk_init();
    }
    if (buffer == NULL || count == 0 ||
        (uint64_t)lba + count > total_sectors()) {
        return false;
    }

    const uint8_t *src = (const uint8_t *)buffer;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t sector = lba + i;
        const uint32_t block = sector / QSPI_CFG_SECTORS_PER_BLOCK;
        const uint32_t offset =
            (sector % QSPI_CFG_SECTORS_PER_BLOCK) * 512u;
        cache_load(block);
        memcpy(s_cache + offset, src, 512u);
        s_cache_dirty = true;
        src += 512u;
        watchdog_update();
    }
    return true;
}

void flash_disk_sync(void) {
    cache_flush();
}
