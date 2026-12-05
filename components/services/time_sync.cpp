#include "time_sync.h"

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
#include <esp_log.h>
#include <esp_netif_sntp.h>

#include "app_state.h"
#include "config_store.h"
#include "pcf85063.h"

static const char *TAG = "time";
static bool s_sntp_started;

void time_sync_apply_tz(const char *posix_tz)
{
    setenv("TZ", posix_tz, 1);
    tzset();
    app_state_mark(CH_TIME);
}

void time_sync_init(void)
{
    time_sync_apply_tz(config_get().timezone);

    const bool rtc_ok = pcf85063_init();
    struct tm utc = {};
    bool valid = false;
    if (rtc_ok && pcf85063_read(&utc)) {
        // mktime() interprets its input as local time, so convert with TZ temporarily at UTC.
        const char *tz = getenv("TZ");
        char saved[64];
        strlcpy(saved, tz ? tz : "UTC0", sizeof(saved));
        setenv("TZ", "UTC0", 1);
        tzset();
        const time_t t = mktime(&utc);
        setenv("TZ", saved, 1);
        tzset();
        struct timeval tv = {t, 0};
        settimeofday(&tv, nullptr);
        valid = true;
        ESP_LOGI(TAG, "time restored from RTC");
    }
    AppState &st = app_state_lock();
    st.rtc_ok = rtc_ok;
    st.time_valid = valid;
    app_state_unlock(CH_TIME | CH_SYSTEM);
}

static void on_sync(struct timeval *tv)
{
    struct tm utc;
    gmtime_r(&tv->tv_sec, &utc);
    pcf85063_write(&utc);
    AppState &st = app_state_lock();
    st.time_valid = true;
    app_state_unlock(CH_TIME);
    ESP_LOGI(TAG, "SNTP sync, RTC updated");
}

void time_sync_start(void)
{
    if (s_sntp_started) {
        return;
    }
    s_sntp_started = true;
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    cfg.sync_cb = on_sync;
    esp_netif_sntp_init(&cfg);
}
