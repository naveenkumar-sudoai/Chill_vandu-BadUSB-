#include <stdint.h>
#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

#include "usb/usb.h"

/*
 * USB identity
 * ------------
 * 0x1209 is the Open Source Hardware VID (pid.codes).  The PID below is a
 * firmware development placeholder; request/assign a unique PID before
 * distributing hardware.  Both values can be overridden at build time.
 */
#ifndef CHILL_VANDU_USB_VID
#define CHILL_VANDU_USB_VID 0x1209
#endif
#ifndef CHILL_VANDU_USB_PID
#define CHILL_VANDU_USB_PID 0x5A10
#endif

#define USB_BCD 0x0200

// ---------------------------------------------------------------------------
// Device descriptor
// ---------------------------------------------------------------------------

tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    // IAD composite: required because CDC uses an Interface Association.
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = CHILL_VANDU_USB_VID,
    .idProduct = CHILL_VANDU_USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01,
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&desc_device;
}

// ---------------------------------------------------------------------------
// HID report descriptor (boot keyboard)
// ---------------------------------------------------------------------------

uint8_t const desc_hid_report[] = {TUD_HID_REPORT_DESC_KEYBOARD()};

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return desc_hid_report;
}

// ---------------------------------------------------------------------------
// Configuration descriptors
// ---------------------------------------------------------------------------

enum {
    ITF_NUM_HID = 0,
    ITF_NUM_CDC,
    ITF_NUM_CDC_DATA,
    ITF_NUM_MSC,
};

#define EPNUM_HID          0x81
#define EPNUM_CDC_NOTIF    0x82
#define EPNUM_CDC_OUT      0x03
#define EPNUM_CDC_IN       0x83
#define EPNUM_MSC_OUT      0x04
#define EPNUM_MSC_IN       0x84

#define CONFIG_LEN_COMMON (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_CDC_DESC_LEN)
#define CONFIG_LEN_MSC    (CONFIG_LEN_COMMON + TUD_MSC_DESC_LEN)

static uint8_t const desc_configuration_no_msc[] = {
    TUD_CONFIG_DESCRIPTOR(1, 3, 0, CONFIG_LEN_COMMON, 0, 100),
    TUD_HID_DESCRIPTOR(ITF_NUM_HID, 0, HID_ITF_PROTOCOL_KEYBOARD,
                       sizeof(desc_hid_report), EPNUM_HID,
                       CFG_TUD_HID_EP_BUFSIZE, 1),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT,
                       EPNUM_CDC_IN, 64),
};

static uint8_t const desc_configuration_msc[] = {
    TUD_CONFIG_DESCRIPTOR(1, 4, 0, CONFIG_LEN_MSC, 0, 100),
    TUD_HID_DESCRIPTOR(ITF_NUM_HID, 0, HID_ITF_PROTOCOL_KEYBOARD,
                       sizeof(desc_hid_report), EPNUM_HID,
                       CFG_TUD_HID_EP_BUFSIZE, 1),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT,
                       EPNUM_CDC_IN, 64),
    TUD_MSC_DESCRIPTOR(ITF_NUM_MSC, 5, EPNUM_MSC_OUT, EPNUM_MSC_IN, 64),
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_usb_include_msc ? desc_configuration_msc
                             : desc_configuration_no_msc;
}

// ---------------------------------------------------------------------------
// String descriptors
// ---------------------------------------------------------------------------

enum {
    STRING_LANGID = 0,
    STRING_MANUFACTURER,
    STRING_PRODUCT,
    STRING_SERIAL,
    STRING_CDC,
    STRING_MSC,
};

static uint16_t s_string_desc[32];
static char s_serial[17];

static const char *string_for_index(uint8_t index) {
    switch (index) {
        case STRING_MANUFACTURER:
            return "Chill Vandu";
        case STRING_PRODUCT:
            return "Chill Vandu Rev 2.0 Multi-Mode";
        case STRING_SERIAL:
            if (s_serial[0] == '\0') {
                pico_get_unique_board_id_string(s_serial, sizeof(s_serial));
            }
            return s_serial;
        case STRING_CDC:
            return "Chill Vandu CLI";
        case STRING_MSC:
            return "Chill Vandu Config Drive";
        default:
            return NULL;
    }
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;

    if (index == STRING_LANGID) {
        s_string_desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4u);
        s_string_desc[1] = 0x0409u;  // English (US)
        return s_string_desc;
    }

    const char *str = string_for_index(index);
    if (str == NULL) {
        return NULL;
    }

    uint8_t count = 0;
    for (; str[count] != '\0' && count < 31u; ++count) {
        s_string_desc[1u + count] = (uint16_t)(uint8_t)str[count];
    }
    s_string_desc[0] =
        (uint16_t)((TUSB_DESC_STRING << 8) | (uint16_t)(2u + 2u * count));
    return s_string_desc;
}
