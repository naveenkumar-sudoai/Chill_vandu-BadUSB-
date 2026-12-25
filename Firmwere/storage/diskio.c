#include <stdint.h>

#include "hardware/watchdog.h"
#include "storage/sd_card.h"
#include "storage/storage.h"
#include "storage/storage_flash.h"

#include "ff.h"
#include "diskio.h"

/*
 * FatFs logical drive mapping:
 *   0 -> microSD (SPI)
 *   1 -> reserved QSPI flash fallback volume
 */

static DSTATUS sd_status(void) {
    DSTATUS status = 0;
    if (!sd_card_present()) {
        status |= STA_NODISK;
    }
    if (!sd_card_is_initialized()) {
        status |= STA_NOINIT;
    }
    return status;
}

DSTATUS disk_status(BYTE pdrv) {
    switch (pdrv) {
        case 0:
            return sd_status();
        case 1:
            return 0;
        default:
            return STA_NOINIT;
    }
}

DSTATUS disk_initialize(BYTE pdrv) {
    switch (pdrv) {
        case 0:
            if (!sd_card_present()) {
                return STA_NODISK | STA_NOINIT;
            }
            if (sd_card_is_initialized()) {
                return 0;
            }
            return (sd_card_init() == SD_CARD_OK) ? 0
                                                  : (STA_NOINIT | STA_NODISK);
        case 1:
            return 0;
        default:
            return STA_NOINIT;
    }
}

static bool lba_fits(uint64_t sector, UINT count, uint64_t total) {
    return sector <= UINT32_MAX && count != 0 &&
           sector + (uint64_t)count <= total;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (buff == NULL || count == 0) {
        return RES_PARERR;
    }
    watchdog_update();

    if (pdrv == 0) {
        if (!sd_card_present()) {
            return RES_NOTRDY;
        }
        if (!sd_card_is_initialized()) {
            return RES_NOTRDY;
        }
        if (!lba_fits((uint64_t)sector, count, sd_card_sector_count())) {
            return RES_PARERR;
        }
        return sd_card_read((uint32_t)sector, (uint32_t)count, buff) ==
                       SD_CARD_OK
                   ? RES_OK
                   : RES_ERROR;
    }

    if (pdrv == 1) {
        if (!lba_fits((uint64_t)sector, count,
                      flash_disk_sector_count())) {
            return RES_PARERR;
        }
        return flash_disk_read_sectors((uint32_t)sector, (uint32_t)count,
                                       buff)
                   ? RES_OK
                   : RES_ERROR;
    }
    return RES_PARERR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    if (buff == NULL || count == 0) {
        return RES_PARERR;
    }
    watchdog_update();

    if (pdrv == 0) {
        if (!sd_card_present()) {
            return RES_NOTRDY;
        }
        if (!sd_card_is_initialized()) {
            return RES_NOTRDY;
        }
        if (!lba_fits((uint64_t)sector, count, sd_card_sector_count())) {
            return RES_PARERR;
        }
        return sd_card_write((uint32_t)sector, (uint32_t)count, buff) ==
                       SD_CARD_OK
                   ? RES_OK
                   : RES_ERROR;
    }

    if (pdrv == 1) {
        if (!lba_fits((uint64_t)sector, count,
                      flash_disk_sector_count())) {
            return RES_PARERR;
        }
        return flash_disk_write_sectors((uint32_t)sector, (uint32_t)count,
                                        buff)
                   ? RES_OK
                   : RES_ERROR;
    }
    return RES_PARERR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    switch (cmd) {
        case CTRL_SYNC:
            if (pdrv == 1) {
                flash_disk_sync();
            }
            return RES_OK;

        case GET_SECTOR_COUNT:
            if (buff == NULL) {
                return RES_PARERR;
            }
            if (pdrv == 0) {
                *(LBA_t *)buff = sd_card_is_initialized()
                                     ? sd_card_sector_count()
                                     : 0;
                return RES_OK;
            }
            if (pdrv == 1) {
                *(LBA_t *)buff = flash_disk_sector_count();
                return RES_OK;
            }
            return RES_PARERR;

        case GET_SECTOR_SIZE:
            if (buff == NULL) {
                return RES_PARERR;
            }
            *(WORD *)buff = 512;
            return RES_OK;

        case GET_BLOCK_SIZE:
            if (buff == NULL) {
                return RES_PARERR;
            }
            if (pdrv == 1) {
                // Erase block size in sectors: 4 KiB / 512 B.
                *(DWORD *)buff = 8;
            } else {
                *(DWORD *)buff = 1;
            }
            return RES_OK;

        default:
            return RES_PARERR;
    }
}
