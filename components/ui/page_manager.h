#pragma once

#include <lvgl.h>

#include "app_state.h"
#include "config_store.h"
#include "page.h"

void page_manager_create(lv_obj_t *screen);
// Rebuilds the list of enabled pages from the config, keeping the current page if possible.
void page_manager_apply_config(const AppConfig &cfg);
void page_manager_next(void);
void page_manager_prev(void);
// Returns true if the visible page changed since the last call (it then needs a full update).
bool page_manager_take_switched(void);
void page_manager_update(const AppState &st, const AppConfig &cfg, uint32_t changes);
// Forwards a BOOT action to the visible page (ignored if it has no input handler).
void page_manager_input(PageInput input, const AppState &st);
// Forces a full update of the visible page on the next tick (e.g. after an overlay closes).
void page_manager_invalidate(void);
void page_manager_toast(const char *text, uint32_t ms);
