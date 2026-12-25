/*
 * Low-level SPI transport for the microSD socket.
 *
 * The RP2040 has no native SDIO controller.  This board uses a PIO SPI
 * engine on GPIO10 (SCK), GPIO11 (MOSI), GPIO12 (MISO), with GPIO15 as a
 * GPIO-driven chip select and GPIO9 as card detect.
 */

#ifndef CHILL_VANDU_SD_SPI_H
#define CHILL_VANDU_SD_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SD_SPI_INIT_HZ       400000u
#define SD_SPI_HIGH_HZ       8000000u

// Initialize PIO/GPIO and run at the 400 kHz identification clock.
bool sd_spi_bus_init(void);

// Switch between the identification clock and the data-transfer clock.
void sd_spi_set_high_speed(bool high_speed);

// Assert/deassert the card chip select.  Deselect emits the extra clocks
// required for the card to release MISO.
void sd_spi_select(void);
void sd_spi_deselect(void);

// Full-duplex byte/buffer transfers (CS is controlled by the caller).
uint8_t sd_spi_xfer(uint8_t tx);
void sd_spi_xfer_buffer(const uint8_t *tx, uint8_t *rx, size_t len);
void sd_spi_write_buffer(const uint8_t *tx, size_t len);
void sd_spi_read_buffer(uint8_t *rx, size_t len);

#ifdef __cplusplus
}
#endif

#endif
