#include "sensor_task.h"

#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "app_state.h"
#include "battery.h"
#include "sdcard.h"
#include "shtc3.h"
#include "wifi_mgr.h"

static void sensor_task(void *)
{
    const bool sht_ok = shtc3_init();
    battery_init();

    for (uint32_t tick = 0;; tick++) {
        if (tick % 30 == 0) {
            float t = 0;
            float h = 0;
            const bool ok = sht_ok && shtc3_read(&t, &h);
            AppState &st = app_state_lock();
            const bool changed = ok != st.sensor_ok || fabsf(t - st.temp_c) >= 0.1f ||
                                 fabsf(h - st.humidity) >= 0.5f;
            st.sensor_ok = ok;
            if (ok) {
                st.temp_c = t;
                st.humidity = h;
            }
            app_state_unlock(changed ? (uint32_t)CH_SENSORS : 0u);
        }
        if (tick % 10 == 0) {
            const float v = battery_read_voltage();
            // Without a cell the sense line floats low; a charging cell sits above ~4.15 V.
            const bool usb = v < 2.5f || v > 4.15f;
            const uint8_t pct = battery_percent(v);
            AppState &st = app_state_lock();
            const bool changed = pct != st.batt_pct || usb != st.on_usb;
            st.batt_v = v;
            st.batt_pct = pct;
            st.on_usb = usb;
            app_state_unlock(changed ? CH_POWER : CH_SYSTEM);
        }
        if (tick % 5 == 0) {
            wifi_mgr_poll();
        }
        if (tick == 3) {
            const bool mounted = sdcard_mount();
            AppState &st = app_state_lock();
            st.sd_size_mb = mounted ? sdcard_size_mb() : 0;
            app_state_unlock(CH_SYSTEM);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void sensor_task_start(void)
{
    xTaskCreatePinnedToCore(sensor_task, "sensors", 4096, nullptr, 3, nullptr, 1);
}
