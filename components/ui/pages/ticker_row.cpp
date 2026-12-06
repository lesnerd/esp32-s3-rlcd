#include "ticker_row.h"

#include <stdio.h>

#include "format.h"
#include "theme.h"

TickerRow ticker_row_create(lv_obj_t *parent, int x, int y, int w, int h, int price_right,
                            const TickerFonts &fonts, int change_right)
{
    TickerRow r;
    r.box = ui_box(parent, x, y, w, h);

    r.symbol = ui_label(r.box, fonts.symbol);
    lv_obj_align(r.symbol, LV_ALIGN_LEFT_MID, 5, 0);

    r.price = ui_label(r.box, fonts.price);
    lv_obj_set_width(r.price, price_right - 40);
    lv_obj_set_style_text_align(r.price, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(r.price, LV_ALIGN_LEFT_MID, 40, 0);

    lv_obj_t *group = ui_box(r.box, 0, 0, 10, 10);
    lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(group, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(group, 2, 0);
    lv_obj_align(group, LV_ALIGN_RIGHT_MID, -(w - change_right), 0);

    r.arrow = ui_label(group, &lv_font_montserrat_12);
    r.change = ui_label(group, fonts.change);
    ui_label_set_inverted(r.change, false);
    return r;
}

void ticker_row_set_selected(TickerRow &row, bool selected)
{
    lv_obj_set_style_border_color(row.box, UI_FG, 0);
    lv_obj_set_style_border_width(row.box, selected ? 2 : 0, 0);
    lv_obj_set_style_radius(row.box, 5, 0);
}

void ticker_row_set(TickerRow &row, const char *symbol, bool valid, bool stale, double price,
                    float change_pct)
{
    if (stale) {
        lv_label_set_text_fmt(row.symbol, "%s*", symbol);
    } else {
        lv_label_set_text(row.symbol, symbol);
    }
    if (!valid) {
        lv_label_set_text(row.price, "--");
        lv_label_set_text(row.arrow, "");
        lv_label_set_text(row.change, "");
        ui_label_set_inverted(row.change, false);
        return;
    }
    char buf[24];
    fmt_price(buf, sizeof(buf), price);
    lv_label_set_text(row.price, buf);
    fmt_change(buf, sizeof(buf), change_pct);
    lv_label_set_text(row.change, buf);
    const bool down = change_pct < 0;
    lv_label_set_text(row.arrow, down ? LV_SYMBOL_DOWN : (change_pct > 0 ? LV_SYMBOL_UP : ""));
    ui_label_set_inverted(row.change, down);
}
