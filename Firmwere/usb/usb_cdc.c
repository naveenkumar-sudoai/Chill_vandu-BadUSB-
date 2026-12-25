#include "usb/usb_cdc.h"

#include <string.h>

#include "tusb.h"

#define CDC_TX_RING_SIZE 2048u

static uint8_t s_tx_ring[CDC_TX_RING_SIZE];
static uint32_t s_tx_head;
static uint32_t s_tx_tail;
static uint32_t s_tx_count;

void usb_cdc_init(void) {
    s_tx_head = 0;
    s_tx_tail = 0;
    s_tx_count = 0;
}

bool usb_cdc_connected(void) {
    return tud_cdc_connected();
}

size_t usb_cdc_write(const void *data, size_t len) {
    if (data == NULL || len == 0) {
        return 0;
    }
    const uint8_t *src = (const uint8_t *)data;
    size_t written = 0;
    while (written < len && s_tx_count < CDC_TX_RING_SIZE) {
        s_tx_ring[s_tx_tail] = src[written];
        s_tx_tail = (s_tx_tail + 1u) % CDC_TX_RING_SIZE;
        ++s_tx_count;
        ++written;
    }
    return written;
}

size_t usb_cdc_write_str(const char *str) {
    if (str == NULL) {
        return 0;
    }
    return usb_cdc_write(str, strlen(str));
}

size_t usb_cdc_read(uint8_t *buffer, size_t len) {
    if (buffer == NULL || len == 0) {
        return 0;
    }
    const uint32_t available = tud_cdc_available();
    if (available == 0) {
        return 0;
    }
    const size_t want = len < available ? len : available;
    return (size_t)tud_cdc_read(buffer, (uint32_t)want);
}

void usb_cdc_task(void) {
    if (!tud_cdc_connected()) {
        return;
    }

    while (s_tx_count > 0) {
        const uint32_t available = tud_cdc_write_available();
        if (available == 0) {
            break;
        }
        const uint32_t contiguous =
            (s_tx_head < s_tx_tail) ? (s_tx_tail - s_tx_head)
                                    : (CDC_TX_RING_SIZE - s_tx_head);
        const uint32_t chunk =
            available < contiguous ? available : contiguous;
        const uint32_t sent = tud_cdc_write(&s_tx_ring[s_tx_head], chunk);
        if (sent == 0) {
            break;
        }
        s_tx_head = (s_tx_head + sent) % CDC_TX_RING_SIZE;
        s_tx_count -= sent;
    }
    (void)tud_cdc_write_flush();
}
