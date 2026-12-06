#pragma once

#include <lvgl.h>

#include "app_state.h"
#include "config_store.h"
#include "detail_store.h"

// Full-screen chart and stats for one stock or coin, drawn over the current page.
void detail_view_create(lv_obj_t *screen);
// `index` is the asset's position in st.stocks / st.coins.
void detail_view_open(AssetKind kind, int index, const AppState &st);
void detail_view_close(void);
bool detail_view_is_open(void);
void detail_view_next_range(void);
void detail_view_next_asset(const AppState &st);
void detail_view_refresh(void);
void detail_view_update(const AppState &st, const AppConfig &cfg, uint32_t changes);
// After closing: returns the last viewed index once, so the list can keep it highlighted.
bool detail_view_take_return(AssetKind kind, int *index);
