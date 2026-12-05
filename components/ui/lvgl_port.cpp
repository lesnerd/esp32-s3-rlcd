#include "lvgl_port.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "board_pins.h"
#include "display_st7305.h"

static SemaphoreHandle_t s_mutex;
static uint16_t *s_buf;

static inline bool is_white(uint16_t c)
{
    const int r = (c >> 11) & 0x1F;
    const int g = (c >> 5) & 0x3F;
    const int b = c & 0x1F;
    return (r * 2 + g + b * 2) > 93;
}

// Direct render mode: s_buf mirrors the whole screen, so only the dirty area is converted.
static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *)
{
    uint8_t *fb = display_framebuffer();
    for (int y = area->y1; y <= area->y2; y++) {
        const uint16_t *row = s_buf + y * BOARD_LCD_WIDTH;
        for (int x = area->x1; x <= area->x2; x++) {
            display_set_pixel(fb, x, y, is_white(row[x]));
        }
    }
    if (lv_display_flush_is_last(disp)) {
        display_flush();
    }
    lv_display_flush_ready(disp);
}

static uint32_t tick_cb(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void lvgl_task(void *)
{
    for (;;) {
        uint32_t delay_ms = 50;
        if (lvgl_port_lock(-1)) {
            delay_ms = lv_timer_handler();
            lvgl_port_unlock();
        }
        if (delay_ms < 5) {
            delay_ms = 5;
        } else if (delay_ms > 100) {
            delay_ms = 100;
        }
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

void lvgl_port_init(void)
{
    display_init();

    s_mutex = xSemaphoreCreateRecursiveMutex();
    lv_init();
    lv_tick_set_cb(tick_cb);

    lv_display_t *disp = lv_display_create(BOARD_LCD_WIDTH, BOARD_LCD_HEIGHT);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    const size_t size = BOARD_LCD_WIDTH * BOARD_LCD_HEIGHT * sizeof(uint16_t);
    s_buf = (uint16_t *)heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    assert(s_buf);
    lv_display_set_buffers(disp, s_buf, nullptr, size, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_antialiasing(disp, false);

    xTaskCreatePinnedToCore(lvgl_task, "lvgl", 8192, nullptr, 5, nullptr, 0);
}

bool lvgl_port_lock(int timeout_ms)
{
    const TickType_t ticks = timeout_ms < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTakeRecursive(s_mutex, ticks) == pdTRUE;
}

void lvgl_port_unlock(void)
{
    xSemaphoreGiveRecursive(s_mutex);
}
