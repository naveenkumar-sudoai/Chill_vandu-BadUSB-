#include "modes/mode1_action/mode1_action.h"

#include <string.h>

#include "class/hid/hid.h"

#include "config/config.h"
#include "logging/logging.h"
#include "modes/hid_player.h"
#include "usb/usb.h"

#define MODE1_USB_LOSS_TIMEOUT_MS 1200u
#define MODE1_LAUNCH_WAIT_MS      700u

static hid_player_t s_player;
static bool s_running;
static bool s_usb_lost;
static uint32_t s_usb_lost_ms;

static bool mode1_build_steps(const chill_config_t *cfg, hid_step_t *steps,
                              size_t *count) {
    size_t n = 0;

    if (cfg->mode1.open_editor) {
        if (cfg->system.host_os == HOST_OS_WINDOWS) {
            steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                      .modifier = KEYBOARD_MODIFIER_LEFTGUI,
                                      .keycode = HID_KEY_R};
            steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                      .wait_ms = MODE1_LAUNCH_WAIT_MS};
            steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                      .text = "notepad"};
            steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                      .keycode = HID_KEY_ENTER};
            steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                      .wait_ms = cfg->mode1.open_delay_ms};
        } else if (cfg->system.host_os == HOST_OS_MACOS) {
            steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                      .modifier = KEYBOARD_MODIFIER_LEFTGUI,
                                      .keycode = HID_KEY_SPACE};
            steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                      .wait_ms = MODE1_LAUNCH_WAIT_MS};
            steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                                      .text = "TextEdit"};
            steps[n++] = (hid_step_t){.type = HID_STEP_KEY,
                                      .keycode = HID_KEY_ENTER};
            steps[n++] = (hid_step_t){.type = HID_STEP_WAIT,
                                      .wait_ms = cfg->mode1.open_delay_ms};
        } else {
            // Linux desktop application launchers are not standardized and
            // could drop the typed text into a shell.  Fail safe: require
            // OPEN_EDITOR=0 and a pre-focused text field on Linux.
            logging_log('E',
                        "MODE1 OPEN_EDITOR=1 is not supported on HOST_OS=linux; "
                        "set OPEN_EDITOR=0");
            return false;
        }
    }

    steps[n++] = (hid_step_t){.type = HID_STEP_TEXT,
                              .text = cfg->mode1.message};
    *count = n;
    return true;
}

bool mode1_start(void) {
    const chill_config_t *cfg = &g_config;
    if (!cfg->mode1.enabled) {
        logging_log('W', "Mode 1 is disabled by configuration");
        return false;
    }
    if (cfg->mode1.message[0] == '\0') {
        logging_log('E', "Mode 1 MESSAGE is empty");
        return false;
    }

    static hid_step_t s_steps[8];
    size_t count = 0;
    if (!mode1_build_steps(cfg, s_steps, &count)) {
        return false;
    }

    hid_player_start(&s_player, s_steps, count, cfg->mode1.delay_ms);
    s_running = true;
    s_usb_lost = false;
    s_usb_lost_ms = 0;
    logging_log('I', "Mode 1 armed: typing %u chars at %u ms",
                (unsigned)strlen(cfg->mode1.message),
                (unsigned)cfg->mode1.delay_ms);
    return true;
}

action_result_t mode1_task(uint32_t now_ms) {
    if (!s_running) {
        return ACTION_RESULT_DONE;
    }

    // No automatic payload should survive a host unplug.  Typing may have
    // been mid-key; abort and release the report.
    if (!usb_is_mounted()) {
        if (!s_usb_lost) {
            s_usb_lost = true;
            s_usb_lost_ms = now_ms;
        } else if ((now_ms - s_usb_lost_ms) >= MODE1_USB_LOSS_TIMEOUT_MS) {
            hid_player_abort(&s_player);
            s_running = false;
            logging_log('W', "Mode 1 aborted: USB host disconnected");
            return ACTION_RESULT_FAILED;
        }
    } else {
        s_usb_lost = false;
    }

    if (hid_player_task(&s_player, now_ms)) {
        s_running = false;
        if (s_player.failed) {
            logging_log('E', "Mode 1 failed: unsupported character or HID error");
            return ACTION_RESULT_FAILED;
        }
        logging_log('I', "Mode 1 payload complete");
        return ACTION_RESULT_DONE;
    }
    return ACTION_RESULT_RUNNING;
}

void mode1_cancel(void) {
    if (!s_running) {
        return;
    }
    hid_player_abort(&s_player);
    s_running = false;
    logging_log('I', "Mode 1 cancelled");
}
