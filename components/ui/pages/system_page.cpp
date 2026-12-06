#include <stdio.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include "format.h"
#include "page.h"
#include "theme.h"
#include "wifi_mgr.h"

namespace {

enum Field { F_BATTERY, F_WIFI, F_IP, F_SETTINGS, F_CLOCK, F_SD, F_UPTIME, F_MEMORY, F_STOCKS, F_COINS, F_COUNT };
const char *kFieldNames[F_COUNT] = {"Battery", "Wi-Fi", "IP", "Settings", "Clock",
                                    "SD card", "Uptime", "Free RAM / PSRAM", "Stocks updated", "Crypto updated"};

lv_obj_t *s_temp;
lv_obj_t *s_hum;
lv_obj_t *s_values[F_COUNT];

lv_obj_t *big_block(lv_obj_t *parent, int x, const char *caption)
{
    lv_obj_t *box = ui_box(parent, x, 6, UI_W / 2, 70);
    lv_obj_t *value = ui_label(box, &lv_font_montserrat_40);
    lv_obj_align(value, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_t *cap = ui_label(box, &lv_font_montserrat_12);
    lv_label_set_text(cap, caption);
    lv_obj_align(cap, LV_ALIGN_BOTTOM_MID, 0, 0);
    return value;
}

void create(lv_obj_t *parent)
{
    s_temp = big_block(parent, 0, "TEMPERATURE");
    s_hum = big_block(parent, UI_W / 2, "HUMIDITY");
    ui_vline(parent, UI_W / 2, 12, 58);
    ui_hline(parent, 8, 84, UI_W - 16);

    const int top = 92;
    const int row_h = 37;
    for (int i = 0; i < F_COUNT; i++) {
        const int col = i % 2;
        const int row = i / 2;
        lv_obj_t *cell = ui_box(parent, col * (UI_W / 2) + 10, top + row * row_h, UI_W / 2 - 16, row_h);
        lv_obj_t *key = ui_label(cell, &lv_font_montserrat_12);
        lv_label_set_text(key, kFieldNames[i]);
        lv_obj_align(key, LV_ALIGN_TOP_LEFT, 0, 0);
        s_values[i] = ui_label(cell, &lv_font_montserrat_16);
        lv_label_set_long_mode(s_values[i], LV_LABEL_LONG_DOT);
        lv_obj_set_width(s_values[i], UI_W / 2 - 16);
        lv_obj_align(s_values[i], LV_ALIGN_TOP_LEFT, 0, 15);
    }
}

void set_ago(lv_obj_t *label, time_t t, const AppConfig &cfg)
{
    if (!t) {
        lv_label_set_text(label, "never");
        return;
    }
    char clock[16];
    fmt_clock(clock, sizeof(clock), t, cfg.clock_12h);
    lv_label_set_text(label, clock);
}

void update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (changes & (CH_SENSORS | CH_CONFIG)) {
        if (st.sensor_ok) {
            char t[16];
            fmt_temp(t, sizeof(t), st.temp_c, cfg.fahrenheit);
            lv_label_set_text(s_temp, t);
            lv_label_set_text_fmt(s_hum, "%d%%", (int)(st.humidity + 0.5f));
        } else {
            lv_label_set_text(s_temp, "--");
            lv_label_set_text(s_hum, "--");
        }
    }

    if (st.batt_v < 2.5f) {
        lv_label_set_text(s_values[F_BATTERY], "USB power, no cell");
    } else {
        lv_label_set_text_fmt(s_values[F_BATTERY], "%d%%  %.2f V%s", st.batt_pct, st.batt_v,
                              st.on_usb ? "  charging" : "");
    }

    switch (st.wifi) {
    case WifiStatus::Connected:
        lv_label_set_text_fmt(s_values[F_WIFI], "%s  %d dBm", st.ssid, st.rssi);
        lv_label_set_text(s_values[F_IP], st.ip);
        lv_label_set_text(s_values[F_SETTINGS], "http://" WIFI_MDNS_HOSTNAME ".local");
        break;
    case WifiStatus::SetupAp:
        lv_label_set_text(s_values[F_WIFI], "Join \"" WIFI_SETUP_AP_SSID "\"");
        lv_label_set_text(s_values[F_IP], "192.168.4.1");
        lv_label_set_text(s_values[F_SETTINGS], "http://192.168.4.1");
        break;
    default:
        lv_label_set_text_fmt(s_values[F_WIFI], "Connecting to %s", st.ssid);
        lv_label_set_text(s_values[F_IP], "-");
        lv_label_set_text(s_values[F_SETTINGS], st.ap_active ? "http://192.168.4.1" : "-");
        break;
    }

    lv_label_set_text(s_values[F_CLOCK], st.time_valid ? (st.rtc_ok ? "Synced, RTC ok" : "Synced")
                                                       : (st.rtc_ok ? "Waiting for NTP" : "Not set"));
    if (st.sd_size_mb) {
        lv_label_set_text_fmt(s_values[F_SD], "%.1f GB", st.sd_size_mb / 1024.0f);
    } else {
        lv_label_set_text(s_values[F_SD], "No card");
    }

    const uint32_t up = (uint32_t)(esp_timer_get_time() / 1000000);
    if (up >= 86400) {
        lv_label_set_text_fmt(s_values[F_UPTIME], "%ud %uh %um", (unsigned)(up / 86400),
                              (unsigned)(up / 3600 % 24), (unsigned)(up / 60 % 60));
    } else {
        lv_label_set_text_fmt(s_values[F_UPTIME], "%uh %um", (unsigned)(up / 3600), (unsigned)(up / 60 % 60));
    }
    lv_label_set_text_fmt(s_values[F_MEMORY], "%u KB / %u KB",
                          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                          (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    set_ago(s_values[F_STOCKS], st.stocks_updated, cfg);
    set_ago(s_values[F_COINS], st.coins_updated, cfg);
}

}  // namespace

extern const Page kSystemPage = {"system", "System", create, update, nullptr};
