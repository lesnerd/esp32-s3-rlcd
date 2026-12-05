#include "status_bar.h"

#include <stdio.h>

#include "format.h"
#include "theme.h"

namespace {

constexpr int kMaxDots = MAX_PAGES;
constexpr int kBars = 4;

lv_obj_t *s_bar;
lv_obj_t *s_clock;
lv_obj_t *s_dots_box;
lv_obj_t *s_dots[kMaxDots];
lv_obj_t *s_temp;
lv_obj_t *s_hum;
lv_obj_t *s_wifi_box;
lv_obj_t *s_wifi_bars[kBars];
lv_obj_t *s_wifi_text;
lv_obj_t *s_bolt;
lv_obj_t *s_batt_pct;
lv_obj_t *s_batt_fill;

lv_obj_t *white_box(lv_obj_t *parent, int x, int y, int w, int h, bool filled)
{
    lv_obj_t *o = ui_box(parent, x, y, w, h);
    lv_obj_set_style_border_color(o, UI_BG, 0);
    lv_obj_set_style_bg_color(o, UI_BG, 0);
    lv_obj_set_style_border_width(o, filled ? 0 : 1, 0);
    lv_obj_set_style_bg_opa(o, filled ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    return o;
}

lv_obj_t *row_item(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *o = ui_box(parent, 0, 0, w, h);
    return o;
}

}  // namespace

void status_bar_create(lv_obj_t *screen)
{
    s_bar = ui_box(screen, 0, 0, UI_W, UI_BAR_H);
    lv_obj_set_style_bg_color(s_bar, UI_FG, 0);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, 0);

    s_clock = ui_label(s_bar, &lv_font_montserrat_14, UI_BG);
    lv_obj_align(s_clock, LV_ALIGN_LEFT_MID, 6, 0);

    s_dots_box = ui_box(s_bar, 0, 0, 10, 6);
    lv_obj_set_flex_flow(s_dots_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_dots_box, 4, 0);
    lv_obj_set_size(s_dots_box, LV_SIZE_CONTENT, 6);
    lv_obj_align(s_dots_box, LV_ALIGN_CENTER, -30, 0);
    for (int i = 0; i < kMaxDots; i++) {
        s_dots[i] = white_box(s_dots_box, 0, 0, 6, 6, false);
        lv_obj_set_style_radius(s_dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_hidden(s_dots[i], true);
    }

    // Right cluster, laid out right-to-left like a phone status bar.
    lv_obj_t *right = ui_box(s_bar, 0, 0, 10, UI_BAR_H);
    lv_obj_set_size(right, LV_SIZE_CONTENT, UI_BAR_H);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 8, 0);
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -5, 0);

    s_temp = ui_label(right, &lv_font_montserrat_14, UI_BG);
    s_hum = ui_label(right, &lv_font_montserrat_14, UI_BG);

    s_wifi_box = row_item(right, 15, 12);
    for (int i = 0; i < kBars; i++) {
        const int h = 3 * (i + 1);
        s_wifi_bars[i] = white_box(s_wifi_box, i * 4, 12 - h, 3, h, false);
    }
    s_wifi_text = ui_label(s_wifi_box, &lv_font_montserrat_12, UI_BG);
    lv_obj_center(s_wifi_text);

    lv_obj_t *batt = row_item(right, 0, UI_BAR_H);
    lv_obj_set_size(batt, LV_SIZE_CONTENT, UI_BAR_H);
    lv_obj_set_flex_flow(batt, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(batt, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(batt, 3, 0);

    s_bolt = ui_label(batt, &lv_font_montserrat_12, UI_BG);
    lv_label_set_text(s_bolt, LV_SYMBOL_CHARGE);
    s_batt_pct = ui_label(batt, &lv_font_montserrat_12, UI_BG);

    lv_obj_t *icon = row_item(batt, 25, 11);
    lv_obj_t *body = white_box(icon, 0, 0, 22, 11, false);
    lv_obj_set_style_radius(body, 2, 0);
    white_box(icon, 22, 3, 2, 5, true);
    s_batt_fill = white_box(icon, 2, 2, 18, 7, true);
}

void status_bar_set_clock(time_t now, bool time_valid, const AppConfig &cfg)
{
    char clock[16];
    fmt_clock(clock, sizeof(clock), time_valid ? now : 0, cfg.clock_12h);
    if (!time_valid) {
        lv_label_set_text(s_clock, clock);
        return;
    }
    struct tm lt;
    localtime_r(&now, &lt);
    char date[24];
    strftime(date, sizeof(date), "%a %d %b", &lt);
    lv_label_set_text_fmt(s_clock, "%s   %s", date, clock);
}

void status_bar_update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (changes & (CH_SENSORS | CH_CONFIG)) {
        if (st.sensor_ok) {
            char t[16];
            fmt_temp(t, sizeof(t), st.temp_c, cfg.fahrenheit);
            lv_label_set_text(s_temp, t);
            lv_label_set_text_fmt(s_hum, "%d%%", (int)(st.humidity + 0.5f));
        } else {
            lv_label_set_text(s_temp, "--\xC2\xB0");
            lv_label_set_text(s_hum, "--%");
        }
    }

    if (changes & CH_WIFI) {
        int level = 0;
        if (st.wifi == WifiStatus::Connected) {
            level = st.rssi >= -55 ? 4 : st.rssi >= -65 ? 3 : st.rssi >= -75 ? 2 : 1;
        }
        const bool setup = st.wifi == WifiStatus::SetupAp;
        for (int i = 0; i < kBars; i++) {
            const bool on = i < level;
            lv_obj_set_style_bg_opa(s_wifi_bars[i], on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(s_wifi_bars[i], on ? 0 : 1, 0);
            lv_obj_set_hidden(s_wifi_bars[i], setup);
        }
        lv_label_set_text(s_wifi_text, setup ? "AP" : "");
    }

    if (changes & CH_POWER) {
        const bool no_cell = st.batt_v < 2.5f;
        lv_obj_set_hidden(s_bolt, !st.on_usb);
        if (no_cell) {
            lv_label_set_text(s_batt_pct, "USB");
        } else {
            lv_label_set_text_fmt(s_batt_pct, "%d%%", st.batt_pct);
        }
        const int pct = no_cell ? 100 : st.batt_pct;
        const int w = pct * 18 / 100;
        lv_obj_set_width(s_batt_fill, w < 1 ? 1 : w);
        lv_obj_set_hidden(s_batt_fill, pct <= 0);
    }
}

void status_bar_set_pages(int count, int current)
{
    for (int i = 0; i < kMaxDots; i++) {
        const bool hidden = i >= count || count < 2;
        lv_obj_set_hidden(s_dots[i], hidden);
        if (hidden) {
            continue;
        }
        lv_obj_set_style_bg_opa(s_dots[i], i == current ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
}
