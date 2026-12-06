#include "ui.h"

#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "buttons.h"
#include "config_store.h"
#include "detail_view.h"
#include "lvgl_port.h"
#include "market.h"
#include "page.h"
#include "page_manager.h"
#include "status_bar.h"
#include "theme.h"

namespace {

const char *TAG = "ui";

AppState s_state;
AppConfig s_cfg;
uint32_t s_cfg_version;
int s_last_minute = -1;
int64_t s_last_nav_ms;
int64_t s_last_system_ms;
bool s_detail_was_open;

int64_t now_ms()
{
    return esp_timer_get_time() / 1000;
}

void restart_cb(lv_timer_t *)
{
    esp_restart();
}

void handle_buttons()
{
    // KEY moves between screens, BOOT moves within the current one.
    button_event_t ev;
    while (buttons_poll(&ev)) {
        s_last_nav_ms = now_ms();
        const bool detail = detail_view_is_open();
        if (ev.action == BUTTON_CLICK && ev.id == BUTTON_KEY) {
            if (detail) {
                detail_view_close();
            } else {
                page_manager_next();
            }
        } else if (ev.action == BUTTON_LONG_PRESS && ev.id == BUTTON_KEY) {
            if (detail) {
                detail_view_refresh();
                page_manager_toast(LV_SYMBOL_REFRESH "  Reloading chart", 1200);
            } else {
                market_request_refresh();
                page_manager_toast(LV_SYMBOL_REFRESH "  Refreshing data", 1500);
            }
        } else if (ev.action == BUTTON_CLICK && ev.id == BUTTON_BOOT) {
            if (detail) {
                detail_view_next_range();
            } else {
                page_manager_input(PageInput::Next, s_state);
            }
        } else if (ev.action == BUTTON_LONG_PRESS && ev.id == BUTTON_BOOT) {
            if (detail) {
                detail_view_next_asset(s_state);
            } else {
                page_manager_input(PageInput::Open, s_state);
            }
        } else if (ev.action == BUTTON_BOTH_HOLD) {
            ESP_LOGW(TAG, "Wi-Fi reset requested");
            page_manager_toast("Wi-Fi reset. Restarting...", 3000);
            config_clear_wifi();
            lv_timer_t *t = lv_timer_create(restart_cb, 1500, nullptr);
            lv_timer_set_repeat_count(t, 1);
        }
    }
}

void ui_tick(lv_timer_t *)
{
    uint32_t changes = app_state_snapshot(&s_state);
    handle_buttons();

    const uint32_t v = config_version();
    if (v != s_cfg_version) {
        s_cfg_version = v;
        s_cfg = config_get();
        page_manager_apply_config(s_cfg);
        changes |= CH_CONFIG | CH_TIME;
    }

    if (s_cfg.rotate_s > 0 && !detail_view_is_open() &&
        now_ms() - s_last_nav_ms >= (int64_t)s_cfg.rotate_s * 1000) {
        s_last_nav_ms = now_ms();
        page_manager_next();
    }

    const time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    if (lt.tm_min != s_last_minute || (changes & (CH_TIME | CH_CONFIG))) {
        s_last_minute = lt.tm_min;
        status_bar_set_clock(now, s_state.time_valid, s_cfg);
        changes |= CH_SYSTEM;
    }
    if (now_ms() - s_last_system_ms >= 10000) {
        s_last_system_ms = now_ms();
        changes |= CH_SYSTEM;
    }

    status_bar_update(s_state, s_cfg, changes);
    if (detail_view_is_open()) {
        detail_view_update(s_state, s_cfg, changes);
        s_detail_was_open = detail_view_is_open();
        return;
    }
    if (s_detail_was_open) {
        s_detail_was_open = false;
        page_manager_invalidate();
    }
    if (page_manager_take_switched()) {
        changes = CH_ALL;
    }
    page_manager_update(s_state, s_cfg, changes);
}

}  // namespace

void ui_init(void)
{
    static const char *ids[MAX_PAGES];
    static const char *titles[MAX_PAGES];
    for (int i = 0; i < kAllPagesCount && i < MAX_PAGES; i++) {
        ids[i] = kAllPages[i]->id;
        titles[i] = kAllPages[i]->title;
    }
    config_set_available_pages(ids, titles, kAllPagesCount);

    buttons_init();

    lvgl_port_lock(-1);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_scrollable(scr, false);
    lv_obj_set_style_bg_color(scr, UI_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(scr, UI_FG, 0);

    status_bar_create(scr);
    page_manager_create(scr);
    detail_view_create(scr);

    s_cfg = config_get();
    s_cfg_version = config_version();
    page_manager_apply_config(s_cfg);
    s_last_nav_ms = now_ms();

    lv_timer_create(ui_tick, 200, nullptr);
    lvgl_port_unlock();
}
