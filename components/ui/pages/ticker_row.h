#pragma once

#include <lvgl.h>

// One "SYMBOL  price  ^ +1.23%" row. Negative changes are drawn inverted (white on black).
struct TickerRow {
    lv_obj_t *box;
    lv_obj_t *symbol;
    lv_obj_t *price;
    lv_obj_t *arrow;
    lv_obj_t *change;
};

struct TickerFonts {
    const lv_font_t *symbol;
    const lv_font_t *price;
    const lv_font_t *change;
};

// `price_right` is the x coordinate where the right-aligned price ends.
TickerRow ticker_row_create(lv_obj_t *parent, int x, int y, int w, int h, int price_right,
                            const TickerFonts &fonts, int change_right);
void ticker_row_set(TickerRow &row, const char *symbol, bool valid, bool stale, double price,
                    float change_pct);
// Draws a rounded outline around the row.
void ticker_row_set_selected(TickerRow &row, bool selected);
