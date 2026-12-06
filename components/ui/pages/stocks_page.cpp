#include <string.h>

#include "detail_view.h"
#include "page.h"
#include "page_common.h"
#include "theme.h"
#include "ticker_row.h"

namespace {

lv_obj_t *s_root;
lv_obj_t *s_grid;
PageFooter s_footer;
TickerRow s_rows[MAX_STOCKS];
int s_n = -1;
ListSelection s_sel;

void layout(int n)
{
    s_n = n;
    lv_obj_clean(s_grid);
    if (n == 0) {
        lv_obj_t *l = ui_label(s_grid, &lv_font_montserrat_16);
        lv_label_set_text(l, "No stocks configured.\nAdd symbols at http://rlcd.local");
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        return;
    }
    const int grid_h = UI_CONTENT_H - UI_FOOTER_H - 2;
    const int cols = n > 10 ? 2 : 1;
    const int rows = (n + cols - 1) / cols;
    int row_h = grid_h / rows;
    if (row_h > 40) {
        row_h = 40;
    }
    const int top = (grid_h - row_h * rows) / 2 + 1;
    const int col_w = UI_W / cols;

    TickerFonts fonts;
    int price_right;
    if (cols == 2) {
        fonts = {&lv_font_montserrat_16, &lv_font_montserrat_14, &lv_font_montserrat_14};
        price_right = 120;
    } else {
        const bool big = row_h >= 30;
        fonts = {big ? &lv_font_montserrat_20 : &lv_font_montserrat_16,
                 big ? &lv_font_montserrat_20 : &lv_font_montserrat_16,
                 big ? &lv_font_montserrat_20 : &lv_font_montserrat_16};
        price_right = 250;
    }
    for (int i = 0; i < n; i++) {
        // Fill column by column so the list reads top-to-bottom like a table.
        const int c = i / rows;
        const int r = i % rows;
        s_rows[i] = ticker_row_create(s_grid, c * col_w, top + r * row_h, col_w, row_h, price_right,
                                      fonts, col_w - 5);
    }
    if (cols == 2) {
        ui_vline(s_grid, col_w, 4, grid_h - 8);
    }
}

void create(lv_obj_t *parent)
{
    s_root = parent;
    s_grid = ui_box(parent, 0, 0, UI_W, UI_CONTENT_H - UI_FOOTER_H);
    s_footer = page_footer_create(parent, "STOCKS");
}

void show_selection()
{
    for (int i = 0; i < s_n; i++) {
        ticker_row_set_selected(s_rows[i], s_sel.visible && i == s_sel.index);
    }
}

void update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (st.n_stocks != s_n) {
        layout(st.n_stocks);
        s_sel.visible = false;
    }
    int returned;
    if (detail_view_take_return(AssetKind::Stock, &returned) && returned < s_n) {
        list_selection_show(s_sel, returned);
        show_selection();
    }
    if (list_selection_expire(s_sel)) {
        show_selection();
    }
    if (changes & (CH_STOCKS | CH_CONFIG)) {
        for (int i = 0; i < st.n_stocks; i++) {
            const Quote &q = st.stocks[i];
            ticker_row_set(s_rows[i], q.symbol, q.valid, q.stale, q.price, q.change_pct);
        }
    }
    page_footer_set_status(s_footer, st, cfg, st.stocks_updated, st.stocks_error);
}

void on_input(PageInput input, const AppState &st)
{
    if (s_n <= 0) {
        return;
    }
    if (input == PageInput::Next) {
        list_selection_next(s_sel, s_n);
        show_selection();
    } else {
        detail_view_open(AssetKind::Stock, s_sel.index < s_n ? s_sel.index : 0, st);
    }
}

}  // namespace

extern const Page kStocksPage = {"stocks", "Stocks", create, update, on_input};
