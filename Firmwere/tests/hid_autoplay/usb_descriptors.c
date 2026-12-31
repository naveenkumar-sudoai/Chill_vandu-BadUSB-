#include <stdint.h>
#include <string.h>

#include "class/hid/hid.h"
#include "pico/unique_id.h"
#include "tusb.h"

/*
 * Deliberately distinct PID from the production firmware so the OS does not
 * reuse the production device's cached configuration.
 */
#define AUTOPLAY_USB_VID 0x1209
#define AUTOPLAY_USB_PID 0x5A11

tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = 0,
    .bDeviceSubClass = 0,
    .bDeviceProtocol = 0,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = AUTOPLAY_USB_VID,
    .idProduct = AUTOPLAY_USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01,
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&desc_device;
}

uint8_t const desc_hid_report_keyboard[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
uint8_t const desc_hid_report_mouse[] = {TUD_HID_REPORT_DESC_MOUSE()};

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
    return (instance == 0) ? desc_hid_report_keyboard : desc_hid_report_mouse;
}

enum {
    ITF_NUM_HID_KEYBOARD = 0,
    ITF_NUM_HID_MOUSE,
    ITF_NUM_TOTAL,
};

#define EPNUM_HID_KEYBOARD 0x81
#define EPNUM_HID_MOUSE    0x82
#define CONFIG_TOTAL_LEN \
    (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_HID_DESC_LEN)

static uint8_t const desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0, 100),
    TUD_HID_DESCRIPTOR(ITF_NUM_HID_KEYBOARD, 0, HID_ITF_PROTOCOL_KEYBOARD,
                       sizeof(desc_hid_report_keyboard),
                       EPNUM_HID_KEYBOARD,
                       CFG_TUD_HID_EP_BUFSIZE, 1),
    TUD_HID_DESCRIPTOR(ITF_NUM_HID_MOUSE, 0, HID_ITF_PROTOCOL_MOUSE,
                       sizeof(desc_hid_report_mouse), EPNUM_HID_MOUSE,
                       CFG_TUD_HID_EP_BUFSIZE, 1),
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

enum {
    STRING_LANGID = 0,
    STRING_MANUFACTURER,
    STRING_PRODUCT,
    STRING_SERIAL,
};

static uint16_t s_string_desc[32];
static char s_serial[17];

static const char *string_for_index(uint8_t index) {
    switch (index) {
        case STRING_MANUFACTURER:
            return "Chill Vandu";
        case STRING_PRODUCT:
            return "Chill Vandu HID Autoplay Test";
        case STRING_SERIAL:
            if (s_serial[0] == '\0') {
                pico_get_unique_board_id_string(s_serial, sizeof(s_serial));
            }
            return s_serial;
        default:
            return NULL;
    }
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;

    if (index == STRING_LANGID) {
        s_string_desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4u);
        s_string_desc[1] = 0x0409u;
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
