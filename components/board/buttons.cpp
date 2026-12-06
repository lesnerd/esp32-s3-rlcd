#include "buttons.h"

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <esp_timer.h>

#include "board_pins.h"

namespace {

constexpr int kTickMs = 10;
constexpr int kDebounceTicks = 3;
constexpr int kLongMs = 800;
constexpr int kBothMs = 5000;

struct Button {
    gpio_num_t pin;
    button_id_t id;
    int stable_ticks;
    bool pressed;
    bool long_fired;
    int held_ms;
};

Button s_buttons[] = {
    {BOARD_BTN_BOOT, BUTTON_BOOT, 0, false, false, 0},
    {BOARD_BTN_KEY, BUTTON_KEY, 0, false, false, 0},
};

// Set once both buttons are down together; suppresses single-button events until both are up.
bool s_combo;
bool s_combo_fired;
int s_combo_ms;

QueueHandle_t s_queue;

void emit(button_id_t id, button_action_t action)
{
    const button_event_t ev = {id, action};
    xQueueSend(s_queue, &ev, 0);
}

void tick(void *)
{
    for (Button &b : s_buttons) {
        const bool down = gpio_get_level(b.pin) == 0;
        if (down != b.pressed) {
            if (++b.stable_ticks >= kDebounceTicks) {
                b.pressed = down;
                b.stable_ticks = 0;
                if (down) {
                    b.held_ms = 0;
                    b.long_fired = false;
                } else if (!b.long_fired && !s_combo) {
                    emit(b.id, BUTTON_CLICK);
                }
            }
        } else {
            b.stable_ticks = 0;
        }
    }

    const bool both = s_buttons[0].pressed && s_buttons[1].pressed;
    if (both) {
        s_combo = true;
        s_combo_ms += kTickMs;
        if (s_combo_ms >= kBothMs && !s_combo_fired) {
            s_combo_fired = true;
            emit(BUTTON_BOOT, BUTTON_BOTH_HOLD);
        }
    } else {
        s_combo_ms = 0;
        if (!s_buttons[0].pressed && !s_buttons[1].pressed) {
            s_combo = false;
            s_combo_fired = false;
        }
    }

    for (Button &b : s_buttons) {
        if (b.pressed && !b.long_fired && !s_combo) {
            b.held_ms += kTickMs;
            if (b.held_ms >= kLongMs) {
                b.long_fired = true;
                emit(b.id, BUTTON_LONG_PRESS);
            }
        }
    }
}

}  // namespace

void buttons_init(void)
{
    s_queue = xQueueCreate(8, sizeof(button_event_t));

    gpio_config_t io = {};
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pin_bit_mask = (1ULL << BOARD_BTN_BOOT) | (1ULL << BOARD_BTN_KEY);
    ESP_ERROR_CHECK(gpio_config(&io));

    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "buttons";
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, kTickMs * 1000));
}

bool buttons_poll(button_event_t *out)
{
    return s_queue && xQueueReceive(s_queue, out, 0) == pdTRUE;
}
