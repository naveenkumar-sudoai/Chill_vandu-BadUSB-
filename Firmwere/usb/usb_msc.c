#include "usb/usb_msc.h"

#include <string.h>

#include "class/msc/msc.h"
#include "storage/storage.h"
#include "tusb.h"

static bool s_host_ejected;

static void fill_ascii(uint8_t *dst, size_t len, const char *src) {
    memset(dst, ' ', len);
    size_t i = 0;
    while (src[i] != '\0' && i < len) {
        dst[i] = (uint8_t)src[i];
        ++i;
    }
}

void usb_msc_init(void) {
    s_host_ejected = false;
}

void usb_msc_reset_host_state(void) {
    s_host_ejected = false;
    // If the host had dirty sectors in our QSPI write cache, commit them now
    // that the host is detached.
    storage_msc_flush();
}

bool usb_msc_host_ejected(void) {
    return s_host_ejected;
}

// ---------------------------------------------------------------------------
// TinyUSB MSC callbacks
// ---------------------------------------------------------------------------

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8],
                        uint8_t product_id[16], uint8_t product_rev[4]) {
    (void)lun;
    fill_ascii(vendor_id, 8, "ChillVD");
    fill_ascii(product_id, 16, "ChillVandu Config");
    fill_ascii(product_rev, 4, "1.00");
}

bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    (void)lun;
    if (storage_msc_media_ready()) {
        return true;
    }
    // Medium not present / not ready.  The host will retry; this is the same
    // sense pair TinyUSB's own examples use.
    (void)tud_msc_set_sense(0, SCSI_SENSE_NOT_READY, 0x3A, 0x00);
    return false;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count,
                         uint16_t *block_size) {
    (void)lun;
    if (block_count != NULL) {
        *block_count = storage_msc_sector_count();
    }
    if (block_size != NULL) {
        *block_size = 512;
    }
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                          void *buffer, uint32_t bufsize) {
    (void)lun;
    if (bufsize == 0 || buffer == NULL) {
        return 0;
    }
    if (!storage_msc_read(lba, offset, buffer, bufsize)) {
        return -1;
    }
    // The host is actively using the volume again (for example after
    // remounting it), so the ejected state is no longer a save gate.
    s_host_ejected = false;
    return (int32_t)bufsize;
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset,
                           uint8_t *buffer, uint32_t bufsize) {
    (void)lun;
    if (bufsize == 0 || buffer == NULL) {
        return 0;
    }
    if (!storage_msc_write(lba, offset, buffer, bufsize)) {
        return -1;
    }
    s_host_ejected = false;
    return (int32_t)bufsize;
}

int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16],
                        void *buffer, uint16_t bufsize) {
    (void)lun;
    (void)scsi_cmd;
    (void)buffer;
    (void)bufsize;
    // No vendor-specific SCSI commands are implemented.
    return -1;
}

void tud_msc_write10_complete_cb(uint8_t lun) {
    (void)lun;
    storage_msc_flush();
}

void tud_msc_read10_complete_cb(uint8_t lun) {
    (void)lun;
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start,
                           bool load_eject) {
    (void)lun;
    (void)power_condition;
    if (load_eject) {
        // start=0/load_eject=1 is the host safely removing/ejecting media.
        s_host_ejected = !start;
    }
    return true;
}

bool tud_msc_prevent_allow_medium_removal_cb(uint8_t lun,
                                             uint8_t prohibit_removal,
                                             uint8_t control) {
    (void)lun;
    (void)prohibit_removal;
    (void)control;
    return true;
}

bool tud_msc_is_writable_cb(uint8_t lun) {
    (void)lun;
    return storage_msc_media_ready();
}
