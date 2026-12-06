#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUTTON_BOOT = 0,
    BUTTON_KEY = 1,
} button_id_t;

typedef enum {
    BUTTON_CLICK,
    BUTTON_LONG_PRESS,  // held 0.8 s on its own
    BUTTON_BOTH_HOLD,   // both buttons held 5 s (reported with id BUTTON_BOOT)
} button_action_t;

typedef struct {
    button_id_t id;
    button_action_t action;
} button_event_t;

void buttons_init(void);
// Non-blocking. Returns true if an event was dequeued.
bool buttons_poll(button_event_t *out);
