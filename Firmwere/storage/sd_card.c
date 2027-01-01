#include "storage/sd_card.h"

#include <string.h>

#include "board/board.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#include "storage/sd_spi.h"

/*
 * SD SPI protocol notes
 * ---------------------
 *  - Commands are always six bytes: {0x40|cmd, arg[31:24], ..., crc}.
 *  - In SPI mode the CRC is ignored after CMD0, except that CMD0 and CMD8
 *    must carry valid CRCs (0x95 and 0x87).
 *  - R1 is one byte with bit 7 clear.  R3/R7 add four bytes.
 *  - Data blocks are framed by token 0xFE, 512 bytes, and two CRC bytes.
 *  - SDSC (CCS=0) uses byte addresses; SDHC/SDXC (CCS=1) use block addresses.
 */

enum {
    SD_CMD0_GO_IDLE = 0,
    SD_CMD8_SEND_IF_COND = 8,
    SD_CMD9_SEND_CSD = 9,
    SD_CMD16_SET_BLOCKLEN = 16,
    SD_CMD17_READ_SINGLE_BLOCK = 17,
    SD_CMD24_WRITE_SINGLE_BLOCK = 24,
    SD_CMD41_SEND_OP_COND = 41,
    SD_CMD55_APP_CMD = 55,
    SD_CMD58_READ_OCR = 58,
};

enum {
    SD_R1_IDLE = 0x01,
    SD_R1_ILLEGAL_COMMAND = 0x04,
    SD_R1_NO_RESPONSE = 0xFF,
    SD_DATA_TOKEN = 0xFE,
    SD_DATA_ACCEPTED_MASK = 0x1F,
    SD_DATA_ACCEPTED = 0x05,
};

#define SD_OCR_CCS_BIT        (1u << 30)
#define SD_OCR_33V_BIT        (1u << 20)
#define SD_CMD_TIMEOUT_US     200000u
#define SD_READY_TIMEOUT_US   500000u
#define SD_TOKEN_TIMEOUT_US   250000u
#define SD_WRITE_BUSY_US      750000u
#define SD_INIT_TIMEOUT_US    2000000u

static bool s_initialized;
static bool s_high_capacity;
static uint32_t s_sector_count;

static uint64_t now_us(void) {
    return time_us_64();
}

static bool timeout_expired(uint64_t start, uint64_t timeout_us) {
    return (now_us() - start) >= timeout_us;
}

static uint8_t sd_send_command(uint8_t cmd, uint32_t arg, uint8_t crc) {
    uint8_t packet[6];
    packet[0] = (uint8_t)(0x40u | (cmd & 0x3Fu));
    packet[1] = (uint8_t)(arg >> 24);
    packet[2] = (uint8_t)(arg >> 16);
    packet[3] = (uint8_t)(arg >> 8);
    packet[4] = (uint8_t)arg;
    packet[5] = crc;
    sd_spi_write_buffer(packet, sizeof(packet));

    const uint64_t start = now_us();
    uint8_t r1 = SD_R1_NO_RESPONSE;
    while (!timeout_expired(start, SD_CMD_TIMEOUT_US)) {
        r1 = sd_spi_xfer(0xFF);
        if ((r1 & 0x80u) == 0) {
            return r1;
        }
    }
    return SD_R1_NO_RESPONSE;
}

static bool sd_wait_not_busy(uint64_t timeout_us) {
    const uint64_t start = now_us();
    while (!timeout_expired(start, timeout_us)) {
        if (sd_spi_xfer(0xFF) == 0xFF) {
            return true;
        }
    }
    return false;
}

static void sd_deselect(void) {
    sd_spi_deselect();
}

static void sd_begin(void) {
    sd_spi_select();
    // Give the card one byte of clocks after CS assertion.
    (void)sd_spi_xfer(0xFF);
}

static bool sd_read_data(uint8_t *buffer, size_t length) {
    const uint64_t start = now_us();
    while (!timeout_expired(start, SD_TOKEN_TIMEOUT_US)) {
        if (sd_spi_xfer(0xFF) == SD_DATA_TOKEN) {
            sd_spi_read_buffer(buffer, length);
            // Two CRC bytes; verification is disabled in SPI mode.
            (void)sd_spi_xfer(0xFF);
            (void)sd_spi_xfer(0xFF);
            return true;
        }
    }
    return false;
}

static bool sd_read_csd(uint8_t csd[16]) {
    sd_begin();
    const uint8_t r1 = sd_send_command(SD_CMD9_SEND_CSD, 0, 0xFF);
    if (r1 != 0) {
        sd_deselect();
        return false;
    }
    const bool ok = sd_read_data(csd, 16);
    sd_deselect();
    return ok;
}

static uint32_t bits_from_csd(const uint8_t csd[16], unsigned high_bit,
                              unsigned low_bit) {
    // CSD bits are numbered from 127 (MSB of csd[0]) down to 0.
    uint32_t value = 0;
    for (unsigned bit = high_bit + 1; bit > low_bit; --bit) {
        const unsigned index = bit - 1;
        const unsigned byte_index = (127u - index) / 8u;
        const unsigned bit_in_byte = 7u - ((127u - index) % 8u);
        value = (value << 1) |
                ((csd[byte_index] >> bit_in_byte) & 0x01u);
    }
    return value;
}

static bool csd_to_sector_count(const uint8_t csd[16], uint32_t *out) {
    const unsigned structure = bits_from_csd(csd, 127, 126);

    if (structure == 0) {
        // CSD version 1.0 (SDSC).
        const uint32_t c_size = bits_from_csd(csd, 73, 62);
        const uint32_t c_size_mult = bits_from_csd(csd, 49, 47);
        const uint32_t read_bl_len = bits_from_csd(csd, 83, 80);
        if (read_bl_len > 11) {
            return false;
        }
        const uint64_t block_len = 1ull << read_bl_len;
        const uint64_t mult = 1ull << (c_size_mult + 2);
        const uint64_t capacity =
            ((uint64_t)c_size + 1ull) * mult * block_len;
        const uint64_t sectors = capacity / SD_CARD_BLOCK_SIZE;
        if (sectors == 0 || sectors > 0xFFFFFFFFull) {
            return false;
        }
        *out = (uint32_t)sectors;
        return true;
    }

    if (structure == 1) {
        // CSD version 2.0 (SDHC/SDXC): capacity = (C_SIZE+1) * 512 KiB.
        const uint32_t c_size = bits_from_csd(csd, 69, 48);
        const uint64_t sectors = ((uint64_t)c_size + 1ull) * 1024ull;
        if (sectors == 0 || sectors > 0xFFFFFFFFull) {
            return false;
        }
        *out = (uint32_t)sectors;
        return true;
    }

    return false;
}

static uint8_t sd_send_acmd41(uint32_t arg) {
    // CS must stay asserted across CMD55 and ACMD41.
    sd_begin();
    uint8_t r1 = sd_send_command(SD_CMD55_APP_CMD, 0, 0xFF);
    if (r1 & 0x80u) {
        sd_deselect();
        return r1;
    }
    (void)sd_spi_xfer(0xFF);
    (void)sd_spi_xfer(0xFF);
    r1 = sd_send_command(SD_CMD41_SEND_OP_COND, arg, 0xFF);
    sd_deselect();
    return r1;
}

static uint8_t sd_go_idle(void) {
    uint8_t r1 = SD_R1_NO_RESPONSE;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        sd_begin();
        r1 = sd_send_command(SD_CMD0_GO_IDLE, 0, 0x95);
        sd_deselect();
        if (r1 == SD_R1_IDLE) {
            return r1;
        }
        sleep_ms(5);
    }
    return r1;
}

static bool sd_initialize_protocol(void) {
    // 74+ clocks with CS high and DI high puts the card into native mode.
    uint8_t ff[10];
    memset(ff, 0xFF, sizeof(ff));
    gpio_put(BOARD_SD_CS_GPIO, 1);
    sd_spi_write_buffer(ff, sizeof(ff));
    sleep_ms(2);

    if (sd_go_idle() != SD_R1_IDLE) {
        return false;
    }

    // CMD8 probes for SD v2.  A v1 card answers with illegal-command.
    sd_begin();
    uint8_t r1 = sd_send_command(SD_CMD8_SEND_IF_COND, 0x000001AAu, 0x87);
    bool v2 = false;
    if (r1 == SD_R1_IDLE) {
        uint8_t r7[4];
        sd_spi_read_buffer(r7, sizeof(r7));
        // Voltage range 2.7-3.6 V and check pattern 0xAA must echo.
        if (r7[2] == 0x01 && r7[3] == 0xAA) {
            v2 = true;
        }
    } else if (r1 != (SD_R1_IDLE | SD_R1_ILLEGAL_COMMAND)) {
        sd_deselect();
        return false;
    }
    sd_deselect();

    // ACMD41 loop.  HCS is only valid for v2 cards.
    const uint32_t acmd_arg = v2 ? SD_OCR_CCS_BIT : 0u;
    const uint64_t start = now_us();
    uint8_t acmd_r1 = SD_R1_IDLE;
    do {
        if (timeout_expired(start, SD_INIT_TIMEOUT_US)) {
            return false;
        }
        acmd_r1 = sd_send_acmd41(acmd_arg);
        if (acmd_r1 & SD_R1_ILLEGAL_COMMAND) {
            return false;
        }
        sleep_ms(1);
    } while (acmd_r1 == SD_R1_IDLE);
    if (acmd_r1 != 0) {
        return false;
    }

    // Read OCR to validate the voltage window and determine CCS.
    sd_begin();
    r1 = sd_send_command(SD_CMD58_READ_OCR, 0, 0xFF);
    if (r1 != 0) {
        sd_deselect();
        return false;
    }
    uint8_t ocr[4];
    sd_spi_read_buffer(ocr, sizeof(ocr));
    sd_deselect();
    const uint32_t ocr_value =
        ((uint32_t)ocr[0] << 24) | ((uint32_t)ocr[1] << 16) |
        ((uint32_t)ocr[2] << 8) | (uint32_t)ocr[3];
    if ((ocr_value & SD_OCR_33V_BIT) == 0) {
        return false;
    }
    s_high_capacity = v2 && ((ocr_value & SD_OCR_CCS_BIT) != 0);

    // Capacity comes from the CSD.
    uint8_t csd[16];
    if (!sd_read_csd(csd)) {
        return false;
    }
    if (!csd_to_sector_count(csd, &s_sector_count)) {
        return false;
    }

    // SDSC requires the 512-byte block length; SDHC/SDXC ignores it but
    // accepts the standard value.
    sd_begin();
    r1 = sd_send_command(SD_CMD16_SET_BLOCKLEN, SD_CARD_BLOCK_SIZE, 0xFF);
    sd_deselect();
    if (r1 != 0) {
        return false;
    }

    return true;
}

sd_card_result_t sd_card_init(void) {
    sd_card_deinit();

#ifndef CHILL_VANDU_FORCE_SD
    if (!sd_card_present()) {
        return SD_CARD_NOT_PRESENT;
    }
#endif
    if (!sd_spi_bus_init()) {
        return SD_CARD_IO_ERROR;
    }

    sd_spi_set_high_speed(false);
    if (!sd_initialize_protocol()) {
        sd_card_deinit();
        return SD_CARD_IO_ERROR;
    }

    sd_spi_set_high_speed(true);
    s_initialized = true;
    return SD_CARD_OK;
}

void sd_card_deinit(void) {
    s_initialized = false;
    s_high_capacity = false;
    s_sector_count = 0;
    if (sd_spi_bus_init()) {
        gpio_put(BOARD_SD_CS_GPIO, 1);
    }
}

bool sd_card_present(void) {
    return board_sd_card_present_raw();
}

bool sd_card_is_initialized(void) {
    return s_initialized;
}

uint64_t sd_card_sector_count(void) {
    return s_sector_count;
}

static uint32_t sd_block_address(uint32_t lba) {
    return s_high_capacity ? lba : (lba * SD_CARD_BLOCK_SIZE);
}

static bool sd_read_single(uint32_t lba, uint8_t *buffer) {
    sd_begin();
    const uint8_t r1 =
        sd_send_command(SD_CMD17_READ_SINGLE_BLOCK, sd_block_address(lba),
                        0xFF);
    if (r1 != 0) {
        sd_deselect();
        return false;
    }

    const bool ok = sd_read_data(buffer, SD_CARD_BLOCK_SIZE);
    sd_deselect();
    return ok;
}

static bool sd_write_single(uint32_t lba, const uint8_t *buffer) {
    sd_begin();
    uint8_t r1 =
        sd_send_command(SD_CMD24_WRITE_SINGLE_BLOCK, sd_block_address(lba),
                        0xFF);
    if (r1 != 0) {
        sd_deselect();
        return false;
    }

    const uint8_t token = SD_DATA_TOKEN;
    sd_spi_write_buffer(&token, 1);
    sd_spi_write_buffer(buffer, SD_CARD_BLOCK_SIZE);

    // CRC is not checked in SPI mode after CMD0; still send two bytes.
    const uint8_t crc[2] = {0xFF, 0xFF};
    sd_spi_write_buffer(crc, sizeof(crc));

    // Data response token: xxx0_0101.  Wait through the 0xFF gap first.
    const uint64_t start = now_us();
    uint8_t response = 0xFF;
    while (!timeout_expired(start, SD_TOKEN_TIMEOUT_US)) {
        response = sd_spi_xfer(0xFF);
        if (response != 0xFF) {
            break;
        }
    }
    if ((response & SD_DATA_ACCEPTED_MASK) != SD_DATA_ACCEPTED) {
        sd_deselect();
        return false;
    }

    // The card holds DO low while programming.
    if (!sd_wait_not_busy(SD_WRITE_BUSY_US)) {
        sd_deselect();
        return false;
    }

    sd_deselect();
    return true;
}

sd_card_result_t sd_card_read(uint32_t lba, uint32_t count, void *buffer) {
    if (!s_initialized) {
        return SD_CARD_NOT_INITIALIZED;
    }
    if (buffer == NULL || count == 0) {
        return SD_CARD_BAD_ARGUMENT;
    }
    if (!sd_card_present()) {
        s_initialized = false;
        return SD_CARD_NOT_PRESENT;
    }
    if ((uint64_t)lba + count > s_sector_count) {
        return SD_CARD_BAD_ARGUMENT;
    }

    uint8_t *dst = (uint8_t *)buffer;
    for (uint32_t i = 0; i < count; ++i) {
        if (!sd_read_single(lba + i, dst)) {
            s_initialized = false;
            return SD_CARD_IO_ERROR;
        }
        dst += SD_CARD_BLOCK_SIZE;
        watchdog_update();
    }
    return SD_CARD_OK;
}

sd_card_result_t sd_card_write(uint32_t lba, uint32_t count,
                               const void *buffer) {
    if (!s_initialized) {
        return SD_CARD_NOT_INITIALIZED;
    }
    if (buffer == NULL || count == 0) {
        return SD_CARD_BAD_ARGUMENT;
    }
    if (!sd_card_present()) {
        s_initialized = false;
        return SD_CARD_NOT_PRESENT;
    }
    if ((uint64_t)lba + count > s_sector_count) {
        return SD_CARD_BAD_ARGUMENT;
    }

    const uint8_t *src = (const uint8_t *)buffer;
    for (uint32_t i = 0; i < count; ++i) {
        if (!sd_write_single(lba + i, src)) {
            s_initialized = false;
            return SD_CARD_IO_ERROR;
        }
        src += SD_CARD_BLOCK_SIZE;
        watchdog_update();
    }
    return SD_CARD_OK;
}
