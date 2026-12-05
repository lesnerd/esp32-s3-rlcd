#include "theme.h"

lv_obj_t *ui_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    return o;
}

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, "");
    return l;
}

void ui_label_set_inverted(lv_obj_t *label, bool inverted)
{
    lv_obj_set_style_bg_color(label, UI_FG, 0);
    lv_obj_set_style_bg_opa(label, inverted ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(label, inverted ? UI_BG : UI_FG, 0);
    lv_obj_set_style_radius(label, 3, 0);
    lv_obj_set_style_pad_hor(label, 3, 0);
}

lv_obj_t *ui_hline(lv_obj_t *parent, int x, int y, int w, lv_color_t color)
{
    lv_obj_t *o = ui_box(parent, x, y, w, 1);
    lv_obj_set_style_bg_color(o, color, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

lv_obj_t *ui_vline(lv_obj_t *parent, int x, int y, int h, lv_color_t color)
{
    lv_obj_t *o = ui_box(parent, x, y, 1, h);
    lv_obj_set_style_bg_color(o, color, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}
