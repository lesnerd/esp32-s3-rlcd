#include "page_common.h"

#include "format.h"
#include "theme.h"
#include "wifi_mgr.h"

void list_selection_next(ListSelection &s, int n)
{
    if (n <= 0) {
        return;
    }
    if (s.visible) {
        s.index = (s.index + 1) % n;
    } else if (s.index >= n) {
        s.index = 0;
    }
    s.visible = true;
    s.touched_ms = lv_tick_get();
}

void list_selection_show(ListSelection &s, int index)
{
    s.index = index;
    s.visible = true;
    s.touched_ms = lv_tick_get();
}

bool list_selection_expire(ListSelection &s)
{
    if (s.visible && lv_tick_elaps(s.touched_ms) > 30000) {
        s.visible = false;
        return true;
    }
    return false;
}

PageFooter page_footer_create(lv_obj_t *parent, const char *title)
{
    PageFooter f;
    ui_hline(parent, 0, UI_CONTENT_H - UI_FOOTER_H, UI_W);
    f.title = ui_label(parent, &lv_font_montserrat_12);
    lv_label_set_text(f.title, title);
    lv_obj_align(f.title, LV_ALIGN_BOTTOM_LEFT, 6, -1);
    f.status = ui_label(parent, &lv_font_montserrat_12);
    lv_obj_align(f.status, LV_ALIGN_BOTTOM_RIGHT, -6, -1);
    return f;
}

void page_footer_set_status(PageFooter &f, const AppState &st, const AppConfig &cfg, time_t updated,
                            bool error)
{
    char clock[16];
    fmt_clock(clock, sizeof(clock), updated, cfg.clock_12h);
    if (st.refreshing && st.wifi == WifiStatus::Connected) {
        lv_label_set_text(f.status, "Updating...");
    } else if (st.wifi == WifiStatus::SetupAp) {
        lv_label_set_text(f.status, "Setup: join Wi-Fi \"" WIFI_SETUP_AP_SSID "\"");
    } else if (st.wifi != WifiStatus::Connected) {
        lv_label_set_text_fmt(f.status, updated ? "Offline - last %s" : "Offline", clock);
    } else if (error) {
        lv_label_set_text_fmt(f.status, updated ? "Fetch failed - last %s" : "Fetch failed", clock);
    } else if (updated) {
        lv_label_set_text_fmt(f.status, "Updated %s", clock);
    } else {
        lv_label_set_text(f.status, "Waiting for data...");
    }
}
