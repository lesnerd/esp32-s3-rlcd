#pragma once

#include <lvgl.h>

#include "app_state.h"
#include "config_store.h"

void page_manager_create(lv_obj_t *screen);
// Rebuilds the list of enabled pages from the config, keeping the current page if possible.
void page_manager_apply_config(const AppConfig &cfg);
void page_manager_next(void);
void page_manager_prev(void);
// Returns true if the visible page changed since the last call (it then needs a full update).
bool page_manager_take_switched(void);
void page_manager_update(const AppState &st, const AppConfig &cfg, uint32_t changes);
void page_manager_toast(const char *text, uint32_t ms);
