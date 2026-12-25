#ifndef CHILL_VANDU_USB_MSC_H
#define CHILL_VANDU_USB_MSC_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void usb_msc_init(void);

// Reset host-side media state after a USB re-enumeration.
void usb_msc_reset_host_state(void);

// True after the host sent START_STOP_UNIT(load_eject=1, start=0).  The CDC
// CLI uses this as the safe gate for SAVE while the editor volume is exposed.
bool usb_msc_host_ejected(void);

#ifdef __cplusplus
}
#endif

#endif
