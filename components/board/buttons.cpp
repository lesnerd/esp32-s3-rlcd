#include "buttons.h"

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <esp_timer.h>

#include "board_pins.h"

namespace {

constexpr int kTickMs = 10;
constexpr int kDebounceTicks = 3;

struct Button {
    gpio_num_t pin;
    button_id_t id;
    int long_ms;
    button_action_t long_action;
    int stable_ticks;
    bool pressed;
    bool long_fired;
    int held_ms;
};

Button s_buttons[] = {
    {BOARD_BTN_BOOT, BUTTON_BOOT, 5000, BUTTON_VERY_LONG_PRESS, 0, false, false, 0},
    {BOARD_BTN_KEY, BUTTON_KEY, 800, BUTTON_LONG_PRESS, 0, false, false, 0},
};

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
                } else if (!b.long_fired) {
                    emit(b.id, BUTTON_CLICK);
                }
            }
        } else {
            b.stable_ticks = 0;
        }
        if (b.pressed && !b.long_fired) {
            b.held_ms += kTickMs;
            if (b.held_ms >= b.long_ms) {
                b.long_fired = true;
                emit(b.id, b.long_action);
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
