#include "page_manager.h"

#include <string.h>

#include "page.h"
#include "status_bar.h"
#include "theme.h"

namespace {

lv_obj_t *s_containers[MAX_PAGES];
int s_active[MAX_PAGES];
int s_n_active;
int s_current;
bool s_switched = true;
lv_obj_t *s_toast;
lv_obj_t *s_toast_label;
lv_timer_t *s_toast_timer;

void show(int idx)
{
    s_current = idx;
    for (int i = 0; i < kAllPagesCount; i++) {
        const bool visible = s_n_active > 0 && i == s_active[s_current];
        lv_obj_set_hidden(s_containers[i], !visible);
    }
    status_bar_set_pages(s_n_active, s_current);
    s_switched = true;
}

void toast_hide(lv_timer_t *t)
{
    lv_obj_set_hidden(s_toast, true);
    lv_timer_pause(t);
}

}  // namespace

void page_manager_create(lv_obj_t *screen)
{
    for (int i = 0; i < kAllPagesCount && i < MAX_PAGES; i++) {
        s_containers[i] = ui_box(screen, 0, UI_BAR_H, UI_W, UI_CONTENT_H);
        lv_obj_set_hidden(s_containers[i], true);
        kAllPages[i]->create(s_containers[i]);
    }

    s_toast = ui_box(screen, 0, 0, 10, 10);
    lv_obj_set_size(s_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(s_toast, UI_FG, 0);
    lv_obj_set_style_bg_opa(s_toast, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_toast, UI_BG, 0);
    lv_obj_set_style_border_width(s_toast, 2, 0);
    lv_obj_set_style_radius(s_toast, 6, 0);
    lv_obj_set_style_pad_hor(s_toast, 14, 0);
    lv_obj_set_style_pad_ver(s_toast, 8, 0);
    s_toast_label = ui_label(s_toast, &lv_font_montserrat_16, UI_BG);
    lv_obj_align(s_toast, LV_ALIGN_CENTER, 0, 10);
    lv_obj_set_hidden(s_toast, true);
    s_toast_timer = lv_timer_create(toast_hide, 1000, nullptr);
    lv_timer_pause(s_toast_timer);
}

void page_manager_apply_config(const AppConfig &cfg)
{
    const int prev_page = s_n_active > 0 ? s_active[s_current] : -1;
    s_n_active = 0;
    for (int p = 0; p < cfg.n_pages; p++) {
        for (int i = 0; i < kAllPagesCount; i++) {
            if (strcmp(cfg.pages[p], kAllPages[i]->id) == 0 && s_n_active < MAX_PAGES) {
                s_active[s_n_active++] = i;
            }
        }
    }
    if (s_n_active == 0) {
        for (int i = 0; i < kAllPagesCount && i < MAX_PAGES; i++) {
            s_active[s_n_active++] = i;
        }
    }
    int idx = 0;
    for (int i = 0; i < s_n_active; i++) {
        if (s_active[i] == prev_page) {
            idx = i;
        }
    }
    show(idx);
}

void page_manager_next(void)
{
    if (s_n_active > 1) {
        show((s_current + 1) % s_n_active);
    }
}

void page_manager_prev(void)
{
    if (s_n_active > 1) {
        show((s_current + s_n_active - 1) % s_n_active);
    }
}

bool page_manager_take_switched(void)
{
    const bool s = s_switched;
    s_switched = false;
    return s;
}

void page_manager_update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (s_n_active == 0 || changes == 0) {
        return;
    }
    kAllPages[s_active[s_current]]->update(st, cfg, changes);
}

void page_manager_input(PageInput input, const AppState &st)
{
    if (s_n_active == 0) {
        return;
    }
    const Page *page = kAllPages[s_active[s_current]];
    if (page->on_input) {
        page->on_input(input, st);
    }
}

void page_manager_invalidate(void)
{
    s_switched = true;
}

void page_manager_toast(const char *text, uint32_t ms)
{
    lv_label_set_text(s_toast_label, text);
    lv_obj_set_hidden(s_toast, false);
    lv_obj_move_foreground(s_toast);
    lv_timer_set_period(s_toast_timer, ms);
    lv_timer_reset(s_toast_timer);
    lv_timer_resume(s_toast_timer);
}
