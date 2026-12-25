/*
 * CDC ACM transport for the optional configuration CLI and debug log.
 *
 * TX is buffered so logging/CLI output never blocks the main loop.  RX is
 * polled by the CLI state machine through usb_cdc_read().
 */

#ifndef CHILL_VANDU_USB_CDC_H
#define CHILL_VANDU_USB_CDC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void usb_cdc_init(void);
void usb_cdc_task(void);
bool usb_cdc_connected(void);

size_t usb_cdc_write(const void *data, size_t len);
size_t usb_cdc_write_str(const char *str);
size_t usb_cdc_read(uint8_t *buffer, size_t len);

#ifdef __cplusplus
}
#endif

#endif
