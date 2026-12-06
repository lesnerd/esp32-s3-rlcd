#pragma once

#include <lvgl.h>

#include "app_state.h"
#include "config_store.h"

// BOOT button actions delivered to the visible page.
enum class PageInput : uint8_t {
    Next,  // BOOT click: move the highlight
    Open,  // BOOT hold: open the highlighted item
};

// A full-screen page below the status bar. To add a page, implement one of these
// in components/ui/pages/ and list it in pages_registry.cpp.
struct Page {
    const char *id;     // stable id stored in the config ("stocks")
    const char *title;  // shown in the settings page
    void (*create)(lv_obj_t *parent);
    // Called while the page is visible. `changes` is a CH_* mask; CH_ALL right after showing.
    void (*update)(const AppState &st, const AppConfig &cfg, uint32_t changes);
    // Optional (may be null): handles BOOT presses while the page is visible.
    void (*on_input)(PageInput input, const AppState &st);
};

extern const Page *const kAllPages[];
extern const int kAllPagesCount;
