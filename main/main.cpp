#include <esp_log.h>

#include "app_state.h"
#include "config_store.h"
#include "i2c_bus.h"
#include "lvgl_port.h"
#include "market.h"
#include "sensor_task.h"
#include "time_sync.h"
#include "ui.h"
#include "web_portal.h"
#include "wifi_mgr.h"

extern "C" void app_main(void)
{
    app_state_init();
    config_init();
    i2c_bus_init();
    time_sync_init();

    lvgl_port_init();
    ui_init();

    sensor_task_start();
    wifi_mgr_start();
    web_portal_start();
    market_start();

    ESP_LOGI("main", "dashboard started");
}
