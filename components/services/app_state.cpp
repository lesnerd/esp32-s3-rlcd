#include "app_state.h"

#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static AppState s_state;
static uint32_t s_changes = CH_ALL;
static SemaphoreHandle_t s_mutex;

void app_state_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    memset(&s_state, 0, sizeof(s_state));
    s_state.wifi = WifiStatus::Off;
}

AppState &app_state_lock(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    return s_state;
}

void app_state_unlock(uint32_t changed)
{
    s_changes |= changed;
    xSemaphoreGive(s_mutex);
}

void app_state_mark(uint32_t changed)
{
    app_state_lock();
    app_state_unlock(changed);
}

uint32_t app_state_snapshot(AppState *out)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *out = s_state;
    const uint32_t changes = s_changes;
    s_changes = 0;
    xSemaphoreGive(s_mutex);
    return changes;
}

void app_state_copy(AppState *out)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *out = s_state;
    xSemaphoreGive(s_mutex);
}
