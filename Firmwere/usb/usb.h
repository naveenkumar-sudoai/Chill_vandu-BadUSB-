/*
 * TinyUSB composite device control and mode-aware descriptor switching.
 */

#ifndef CHILL_VANDU_USB_H
#define CHILL_VANDU_USB_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize TinyUSB (device role, full speed).  Call after chill_board_init().
bool usb_init(void);

// Service TinyUSB and any pending disconnect/reconnect.
void usb_task(void);

// Re-enumerate after the configuration descriptor composition changes.
// Mode code calls this before exposing or removing the MSC interface.
void usb_set_msc_present(bool present);
bool usb_msc_present(void);

// Force a detach/attach cycle (used after a configuration save from the
// editor when the host has ejected the MSC volume).
void usb_reenumerate(void);

// True while an intentional detach/attach cycle has not yet been followed by
// a fresh host SET_CONFIGURATION (tud_mount_cb).
bool usb_reenumeration_busy(void);

bool usb_is_mounted(void);

// Set by usb.c and consumed by usb_descriptors.c.
extern volatile bool g_usb_include_msc;

#ifdef __cplusplus
}
#endif

#endif
