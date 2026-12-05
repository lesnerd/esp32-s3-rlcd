#pragma once

#include <lvgl.h>

#include "app_state.h"
#include "config_store.h"

void status_bar_create(lv_obj_t *screen);
// Redraws the clock (call when the minute changes or the time format changes).
void status_bar_set_clock(time_t now, bool time_valid, const AppConfig &cfg);
void status_bar_update(const AppState &st, const AppConfig &cfg, uint32_t changes);
void status_bar_set_pages(int count, int current);
