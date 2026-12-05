#pragma once

#include <lvgl.h>

#define UI_W 400
#define UI_H 300
#define UI_BAR_H 18
#define UI_CONTENT_H (UI_H - UI_BAR_H)
#define UI_FOOTER_H 16

#define UI_FG lv_color_black()
#define UI_BG lv_color_white()

// Plain, non-scrollable, non-clickable rectangle.
lv_obj_t *ui_box(lv_obj_t *parent, int x, int y, int w, int h);
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color = UI_FG);
// Label with an inverted (filled) background, used for negative changes.
void ui_label_set_inverted(lv_obj_t *label, bool inverted);
lv_obj_t *ui_hline(lv_obj_t *parent, int x, int y, int w, lv_color_t color = UI_FG);
lv_obj_t *ui_vline(lv_obj_t *parent, int x, int y, int h, lv_color_t color = UI_FG);
