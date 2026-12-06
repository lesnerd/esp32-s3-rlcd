#pragma once

#include <lvgl.h>
#include <time.h>

#include "app_state.h"
#include "config_store.h"

struct PageFooter {
    lv_obj_t *title;
    lv_obj_t *status;
};

// Highlighted row on a list page. Hidden until BOOT is pressed; hides again after 30 s idle.
struct ListSelection {
    int index;
    bool visible;
    uint32_t touched_ms;
};

void list_selection_next(ListSelection &s, int n);
void list_selection_show(ListSelection &s, int index);
// Returns true if the highlight just timed out.
bool list_selection_expire(ListSelection &s);

// Footer strip at the bottom of a page: title on the left, data freshness on the right.
PageFooter page_footer_create(lv_obj_t *parent, const char *title);
void page_footer_set_status(PageFooter &f, const AppState &st, const AppConfig &cfg, time_t updated,
                            bool error);
