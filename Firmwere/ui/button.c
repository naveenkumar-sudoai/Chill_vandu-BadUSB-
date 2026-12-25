#include "ui/button.h"

#include "board/board.h"

#define BUTTON_DEBOUNCE_MS    40u
#define BUTTON_LONG_PRESS_MS  1500u
#define BUTTON_QUEUE_SIZE     8u

typedef struct {
    uint gpio;
    bool raw;
    bool stable;
    bool ignore_until_release;
    bool long_fired;
    uint32_t raw_change_ms;
    uint32_t press_ms;
} button_state_t;

typedef struct {
    button_id_t id;
    button_event_t event;
} button_queue_entry_t;

static button_state_t s_buttons[BUTTON_COUNT];
static button_queue_entry_t s_queue[BUTTON_QUEUE_SIZE];
static uint32_t s_queue_head;
static uint32_t s_queue_count;

static uint32_t button_gpio(button_id_t id) {
    switch (id) {
        case BUTTON_MODE1:
            return BOARD_SW_MODE1_GPIO;
        case BUTTON_MODE2:
            return BOARD_SW_MODE2_GPIO;
        case BUTTON_MODE3:
            return BOARD_SW_MODE3_GPIO;
        default:
            return 0;
    }
}

static void queue_event(button_id_t id, button_event_t event) {
    if (s_queue_count >= BUTTON_QUEUE_SIZE) {
        return;
    }
    const uint32_t tail = (s_queue_head + s_queue_count) % BUTTON_QUEUE_SIZE;
    s_queue[tail].id = id;
    s_queue[tail].event = event;
    ++s_queue_count;
}

void button_init(void) {
    s_queue_head = 0;
    s_queue_count = 0;
    const uint32_t now = 0;

    for (uint32_t i = 0; i < BUTTON_COUNT; ++i) {
        button_state_t *b = &s_buttons[i];
        b->gpio = button_gpio((button_id_t)i);
        b->raw = board_button_raw(b->gpio);
        b->stable = b->raw;
        b->ignore_until_release = b->raw;
        b->long_fired = false;
        b->raw_change_ms = now;
        b->press_ms = now;
    }
}

void button_task(uint32_t now_ms) {
    for (uint32_t i = 0; i < BUTTON_COUNT; ++i) {
        button_state_t *b = &s_buttons[i];
        const bool raw_now = board_button_raw(b->gpio);

        if (raw_now != b->raw) {
            b->raw = raw_now;
            b->raw_change_ms = now_ms;
        }

        if (b->raw != b->stable &&
            (now_ms - b->raw_change_ms) >= BUTTON_DEBOUNCE_MS) {
            b->stable = b->raw;
            if (b->stable) {
                // Fresh press.
                b->press_ms = now_ms;
                b->long_fired = false;
                if (b->ignore_until_release) {
                    // This press began while the board was powering up; wait
                    // for a clean release so cold boot can never auto-fire.
                }
            } else {
                if (!b->ignore_until_release && !b->long_fired) {
                    queue_event((button_id_t)i, BUTTON_EVENT_SHORT);
                }
                b->ignore_until_release = false;
            }
        }

        if (b->stable && !b->ignore_until_release && !b->long_fired &&
            (now_ms - b->press_ms) >= BUTTON_LONG_PRESS_MS) {
            b->long_fired = true;
            queue_event((button_id_t)i, BUTTON_EVENT_LONG);
        }
    }
}

bool button_take_event(button_id_t *id, button_event_t *event) {
    if (s_queue_count == 0) {
        return false;
    }
    if (id != NULL) {
        *id = s_queue[s_queue_head].id;
    }
    if (event != NULL) {
        *event = s_queue[s_queue_head].event;
    }
    s_queue_head = (s_queue_head + 1u) % BUTTON_QUEUE_SIZE;
    --s_queue_count;
    return true;
}

bool button_is_down(button_id_t id) {
    if (id >= BUTTON_COUNT) {
        return false;
    }
    return s_buttons[id].stable;
}
