#include <string.h>

#include "detail_view.h"
#include "page.h"
#include "page_common.h"
#include "theme.h"
#include "ticker_row.h"

namespace {

constexpr int kSparkX = 296;
constexpr int kSparkW = UI_W - kSparkX - 6;

lv_obj_t *s_grid;
PageFooter s_footer;
TickerRow s_rows[MAX_COINS];
lv_obj_t *s_lines[MAX_COINS];
lv_point_precise_t s_points[MAX_COINS][SPARK_POINTS];
int s_spark_h;
int s_n = -1;
ListSelection s_sel;

void layout(int n)
{
    s_n = n;
    lv_obj_clean(s_grid);
    if (n == 0) {
        lv_obj_t *l = ui_label(s_grid, &lv_font_montserrat_16);
        lv_label_set_text(l, "No coins configured.\nAdd CoinGecko ids at http://rlcd.local");
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(l);
        return;
    }
    const int grid_h = UI_CONTENT_H - UI_FOOTER_H - 2;
    int row_h = grid_h / n;
    if (row_h > 44) {
        row_h = 44;
    }
    const int top = (grid_h - row_h * n) / 2 + 1;
    const bool big = row_h >= 32;
    const TickerFonts fonts = {big ? &lv_font_montserrat_20 : &lv_font_montserrat_16,
                               big ? &lv_font_montserrat_20 : &lv_font_montserrat_16,
                               big ? &lv_font_montserrat_16 : &lv_font_montserrat_14};
    s_spark_h = row_h - 8;
    for (int i = 0; i < n; i++) {
        const int y = top + i * row_h;
        s_rows[i] = ticker_row_create(s_grid, 0, y, kSparkX - 4, row_h, 175, fonts, kSparkX - 8);
        s_lines[i] = lv_line_create(s_grid);
        lv_obj_set_pos(s_lines[i], kSparkX, y + 4);
        lv_obj_set_size(s_lines[i], kSparkW, s_spark_h);
        lv_obj_set_style_line_width(s_lines[i], 2, 0);
        lv_obj_set_style_line_color(s_lines[i], UI_FG, 0);
        lv_obj_set_style_line_rounded(s_lines[i], false, 0);
    }
    ui_vline(s_grid, kSparkX - 6, 4, grid_h - 8);
}

void set_spark(int i, const Coin &c)
{
    if (c.spark_n < 2) {
        lv_line_set_points(s_lines[i], s_points[i], 0);
        return;
    }
    float lo = c.spark[0];
    float hi = c.spark[0];
    for (int k = 1; k < c.spark_n; k++) {
        lo = c.spark[k] < lo ? c.spark[k] : lo;
        hi = c.spark[k] > hi ? c.spark[k] : hi;
    }
    const float range = hi - lo > 0 ? hi - lo : 1;
    for (int k = 0; k < c.spark_n; k++) {
        s_points[i][k].x = (lv_value_precise_t)(k * (kSparkW - 1) / (c.spark_n - 1));
        s_points[i][k].y = (lv_value_precise_t)((hi - c.spark[k]) / range * (s_spark_h - 2) + 1);
    }
    lv_line_set_points(s_lines[i], s_points[i], c.spark_n);
}

void create(lv_obj_t *parent)
{
    s_grid = ui_box(parent, 0, 0, UI_W, UI_CONTENT_H - UI_FOOTER_H);
    s_footer = page_footer_create(parent, "CRYPTO  24H  |  7D");
}

void show_selection()
{
    for (int i = 0; i < s_n; i++) {
        ticker_row_set_selected(s_rows[i], s_sel.visible && i == s_sel.index);
    }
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
        detail_view_open(AssetKind::Crypto, s_sel.index < s_n ? s_sel.index : 0, st);
    }
}

void update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (st.n_coins != s_n) {
        layout(st.n_coins);
        s_sel.visible = false;
    }
    int returned;
    if (detail_view_take_return(AssetKind::Crypto, &returned) && returned < s_n) {
        list_selection_show(s_sel, returned);
        show_selection();
    }
    if (list_selection_expire(s_sel)) {
        show_selection();
    }
    if (changes & (CH_COINS | CH_CONFIG)) {
        for (int i = 0; i < st.n_coins; i++) {
            const Coin &c = st.coins[i];
            ticker_row_set(s_rows[i], c.symbol, c.valid, c.stale, c.price, c.change_pct);
            set_spark(i, c);
        }
    }
    page_footer_set_status(s_footer, st, cfg, st.coins_updated, st.coins_error);
}

}  // namespace

extern const Page kCryptoPage = {"crypto", "Crypto", create, update, on_input};
