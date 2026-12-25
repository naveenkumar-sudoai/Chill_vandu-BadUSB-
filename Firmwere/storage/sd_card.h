/*
 * Minimal, robust SD-card SPI protocol driver (single-block transfers).
 *
 * Only the operations needed by FatFs and USB MSC are implemented:
 * initialization, CSD capacity discovery, single-block read/write.
 */

#ifndef CHILL_VANDU_SD_CARD_H
#define CHILL_VANDU_SD_CARD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SD_CARD_BLOCK_SIZE 512u

typedef enum {
    SD_CARD_OK = 0,
    SD_CARD_NOT_PRESENT,
    SD_CARD_NOT_INITIALIZED,
    SD_CARD_IO_ERROR,
    SD_CARD_BAD_ARGUMENT,
    SD_CARD_UNSUPPORTED,
} sd_card_result_t;

// Power-up/insertion initialization.  Uses the PIO SPI bus at 400 kHz,
// performs CMD0/CMD8/ACMD41/CMD58/CMD9, then switches to the data clock.
sd_card_result_t sd_card_init(void);

// Drop all latched state (called after removal or on a fatal I/O error).
void sd_card_deinit(void);

// Raw card-detect state (no debounce).
bool sd_card_present(void);

// True after successful initialization and while the media is usable.
bool sd_card_is_initialized(void);
uint64_t sd_card_sector_count(void);

sd_card_result_t sd_card_read(uint32_t lba, uint32_t count, void *buffer);
sd_card_result_t sd_card_write(uint32_t lba, uint32_t count,
                               const void *buffer);

#ifdef __cplusplus
}
#endif

#endif
