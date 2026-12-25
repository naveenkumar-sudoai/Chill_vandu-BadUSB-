#include "modes/hid_player.h"

#include <string.h>

#include "usb/hid_keyboard.h"

enum {
    PHASE_LOAD = 0,
    PHASE_KEY_HOLD,
    PHASE_KEY_GAP,
    PHASE_TEXT_HOLD,
    PHASE_TEXT_GAP,
    PHASE_WAIT,
    PHASE_DONE,
};

#define HID_KEY_HOLD_MS     20u
#define HID_TEXT_HOLD_MS    8u

static bool time_reached(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
}

void hid_player_start(hid_player_t *player, const hid_step_t *steps,
                      size_t step_count, uint16_t inter_key_delay_ms) {
    memset(player, 0, sizeof(*player));
    player->steps = steps;
    player->step_count = step_count;
    player->inter_key_delay_ms = inter_key_delay_ms;
    player->phase = PHASE_LOAD;
    if (step_count == 0) {
        player->finished = true;
        player->phase = PHASE_DONE;
    }
}

static bool map_text_char(const hid_step_t *step, size_t index,
                          uint8_t *modifier, uint8_t *keycode) {
    if (step->text == NULL) {
        return false;
    }
    const char c = step->text[index];
    return hid_keyboard_ascii_to_key(c, modifier, keycode);
}

bool hid_player_task(hid_player_t *player, uint32_t now_ms) {
    if (player == NULL || player->finished) {
        return true;
    }

    for (;;) {
        if (player->step_index >= player->step_count) {
            player->finished = true;
            player->phase = PHASE_DONE;
            (void)hid_keyboard_release();
            return true;
        }

        const hid_step_t *step = &player->steps[player->step_index];

        switch (player->phase) {
            case PHASE_LOAD: {
                if (step->type == HID_STEP_KEY) {
                    if (!hid_keyboard_send(step->modifier, step->keycode)) {
                        return false;
                    }
                    player->deadline_ms = now_ms + HID_KEY_HOLD_MS;
                    player->phase = PHASE_KEY_HOLD;
                } else if (step->type == HID_STEP_TEXT) {
                    if (step->text == NULL) {
                        player->failed = true;
                        player->finished = true;
                        return true;
                    }
                    if (step->text[player->text_index] == '\0') {
                        ++player->step_index;
                        player->text_index = 0;
                        continue;
                    }
                    uint8_t modifier = 0;
                    uint8_t keycode = 0;
                    if (!map_text_char(step, player->text_index, &modifier,
                                       &keycode)) {
                        player->failed = true;
                        player->finished = true;
                        (void)hid_keyboard_release();
                        return true;
                    }
                    if (!hid_keyboard_send(modifier, keycode)) {
                        return false;
                    }
                    player->deadline_ms = now_ms + HID_TEXT_HOLD_MS;
                    player->phase = PHASE_TEXT_HOLD;
                } else if (step->type == HID_STEP_WAIT) {
                    player->deadline_ms = now_ms + step->wait_ms;
                    player->phase = PHASE_WAIT;
                } else {
                    player->failed = true;
                    player->finished = true;
                    return true;
                }
                break;
            }

            case PHASE_KEY_HOLD:
                if (!time_reached(now_ms, player->deadline_ms)) {
                    return false;
                }
                if (!hid_keyboard_release()) {
                    return false;
                }
                player->deadline_ms = now_ms + 20u;
                player->phase = PHASE_KEY_GAP;
                break;

            case PHASE_KEY_GAP:
                if (!time_reached(now_ms, player->deadline_ms)) {
                    return false;
                }
                ++player->step_index;
                player->text_index = 0;
                player->phase = PHASE_LOAD;
                break;

            case PHASE_TEXT_HOLD:
                if (!time_reached(now_ms, player->deadline_ms)) {
                    return false;
                }
                if (!hid_keyboard_release()) {
                    return false;
                }
                player->deadline_ms = now_ms + player->inter_key_delay_ms;
                player->phase = PHASE_TEXT_GAP;
                break;

            case PHASE_TEXT_GAP:
                if (!time_reached(now_ms, player->deadline_ms)) {
                    return false;
                }
                ++player->text_index;
                player->phase = PHASE_LOAD;
                break;

            case PHASE_WAIT:
                if (!time_reached(now_ms, player->deadline_ms)) {
                    return false;
                }
                ++player->step_index;
                player->phase = PHASE_LOAD;
                break;

            default:
                player->failed = true;
                player->finished = true;
                return true;
        }
    }
}

void hid_player_abort(hid_player_t *player) {
    if (player == NULL) {
        return;
    }
    (void)hid_keyboard_release();
    player->finished = true;
    player->phase = PHASE_DONE;
}
