#pragma once

#include <lvgl.h>
#include <time.h>

#include "app_state.h"
#include "config_store.h"

struct PageFooter {
    lv_obj_t *title;
    lv_obj_t *status;
};

// Footer strip at the bottom of a page: title on the left, data freshness on the right.
PageFooter page_footer_create(lv_obj_t *parent, const char *title);
void page_footer_set_status(PageFooter &f, const AppState &st, const AppConfig &cfg, time_t updated,
                            bool error);
