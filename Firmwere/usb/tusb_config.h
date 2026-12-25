/*
 * TinyUSB configuration for the Chill Vandu Rev 2.0 composite device:
 * boot keyboard HID + CDC ACM + (mode-dependent) USB Mass Storage.
 */

#ifndef CHILL_VANDU_TUSB_CONFIG_H
#define CHILL_VANDU_TUSB_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CFG_TUSB_MCU
#error "CFG_TUSB_MCU must be supplied by the Pico SDK TinyUSB integration"
#endif

#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS OPT_OS_PICO
#endif

#ifndef CFG_TUSB_DEBUG
#define CFG_TUSB_DEBUG 0
#endif

#define CFG_TUD_ENABLED 1
#define CFG_TUD_MAX_SPEED OPT_MODE_DEFAULT_SPEED

#ifndef CFG_TUD_ENDPOINT0_SIZE
#define CFG_TUD_ENDPOINT0_SIZE 64
#endif

// Classes
#define CFG_TUD_CDC 1
#define CFG_TUD_MSC 1
#define CFG_TUD_HID 1
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0

// CDC FIFO sizes: enough for CLI lines without excessive SRAM.
#define CFG_TUD_CDC_RX_BUFSIZE 256
#define CFG_TUD_CDC_TX_BUFSIZE 256
#define CFG_TUD_CDC_EP_BUFSIZE 64

// MSC uses one 512-byte sector per transfer.
#define CFG_TUD_MSC_EP_BUFSIZE 512

// HID boot keyboard report is 8 bytes; keep a little headroom.
#define CFG_TUD_HID_EP_BUFSIZE 16

#ifdef __cplusplus
}
#endif

#endif
