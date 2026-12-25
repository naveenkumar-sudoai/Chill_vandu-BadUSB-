#include "storage/sd_spi.h"

#include "board/board.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "pio_spi.h"
#include "spi.pio.h"

/*
 * The SPI program is the Pico SDK's full-duplex CPHA=0/MSB-first program.
 * It shifts four PIO clock cycles per bit (two delay slots per instruction),
 * hence the divider formula below.  CS is deliberately a plain GPIO so the
 * SD protocol can hold it low across command + response + data phases.
 */
static pio_spi_inst_t sd_pio_spi;
static bool sd_bus_ready;

static float sck_divider_for(uint32_t hz) {
    const uint32_t sys_hz = clock_get_hz(clk_sys);
    if (hz == 0) {
        return 1.0f;
    }
    float div = (float)sys_hz / (4.0f * (float)hz);
    if (div < 1.0f) {
        div = 1.0f;
    }
    return div;
}

bool sd_spi_bus_init(void) {
    if (sd_bus_ready) {
        return true;
    }

    // The socket's CD switch pulls GPIO9 to GND when a card is present.
    gpio_init(BOARD_SD_CD_GPIO);
    gpio_set_dir(BOARD_SD_CD_GPIO, GPIO_IN);
    gpio_pull_up(BOARD_SD_CD_GPIO);

    gpio_init(BOARD_SD_CS_GPIO);
    gpio_set_dir(BOARD_SD_CS_GPIO, GPIO_OUT);
    gpio_put(BOARD_SD_CS_GPIO, 1);

    // pio0 / state machine 0 are dedicated to the SD bus.
    const PIO pio = pio0;
    const uint sm = 0;
    const uint offset = pio_add_program(pio, &spi_cpha0_program);

    pio_spi_init(pio, sm, offset, 8, sck_divider_for(SD_SPI_INIT_HZ),
                 false /* CPHA */, false /* CPOL */, BOARD_SD_SCK_GPIO,
                 BOARD_SD_MOSI_GPIO, BOARD_SD_MISO_GPIO);

    sd_pio_spi.pio = pio;
    sd_pio_spi.sm = sm;
    sd_pio_spi.offset = offset;

    sd_bus_ready = true;
    return true;
}

void sd_spi_set_high_speed(bool high_speed) {
    if (!sd_bus_ready) {
        return;
    }
    // Only change the clock while the card is deselected and the state
    // machine has no in-flight byte.
    sd_spi_deselect();
    pio_sm_set_enabled(sd_pio_spi.pio, sd_pio_spi.sm, false);
    pio_sm_clear_fifos(sd_pio_spi.pio, sd_pio_spi.sm);
    pio_sm_set_clkdiv(sd_pio_spi.pio, sd_pio_spi.sm,
                      sck_divider_for(high_speed ? SD_SPI_HIGH_HZ
                                                 : SD_SPI_INIT_HZ));
    pio_sm_set_enabled(sd_pio_spi.pio, sd_pio_spi.sm, true);
}

void sd_spi_select(void) {
    gpio_put(BOARD_SD_CS_GPIO, 0);
}

void sd_spi_deselect(void) {
    gpio_put(BOARD_SD_CS_GPIO, 1);
    // MMC/SDC releases DO in response to SCLK; provide one extra byte so the
    // card and any other bus user cannot drive against each other.
    if (sd_bus_ready) {
        (void)sd_spi_xfer(0xFF);
    }
}

uint8_t sd_spi_xfer(uint8_t tx) {
    uint8_t rx = 0xFF;
    pio_spi_write8_read8_blocking(&sd_pio_spi, &tx, &rx, 1);
    return rx;
}

void sd_spi_xfer_buffer(const uint8_t *tx, uint8_t *rx, size_t len) {
    if (len == 0) {
        return;
    }
    if (tx != NULL && rx != NULL) {
        pio_spi_write8_read8_blocking(&sd_pio_spi, tx, rx, len);
    } else if (tx != NULL) {
        pio_spi_write8_blocking(&sd_pio_spi, tx, len);
    } else if (rx != NULL) {
        pio_spi_read8_blocking(&sd_pio_spi, rx, len);
    }
}

void sd_spi_write_buffer(const uint8_t *tx, size_t len) {
    if (len != 0 && tx != NULL) {
        pio_spi_write8_blocking(&sd_pio_spi, tx, len);
    }
}

void sd_spi_read_buffer(uint8_t *rx, size_t len) {
    if (len != 0 && rx != NULL) {
        pio_spi_read8_blocking(&sd_pio_spi, rx, len);
    }
}
