#ifndef CHILL_VANDU_STORAGE_FLASH_H
#define CHILL_VANDU_STORAGE_FLASH_H

#include <stdbool.h>
#include <stdint.h>

void flash_disk_init(void);
uint32_t flash_disk_sector_count(void);
bool flash_disk_read_sectors(uint32_t lba, uint32_t count, void *buffer);
bool flash_disk_write_sectors(uint32_t lba, uint32_t count,
                              const void *buffer);
void flash_disk_sync(void);
void flash_disk_invalidate(void);

#endif
