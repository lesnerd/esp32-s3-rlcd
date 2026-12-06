#include "detail_view.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "format.h"
#include "theme.h"

namespace {

constexpr int kRanges = (int)DetailRange::Count;
constexpr int kTabsY = 44;
constexpr int kTabW = UI_W / kRanges;
constexpr int kChartX = 6;
constexpr int kChartY = 68;
constexpr int kChartW = 340;
constexpr int kChartH = 122;
constexpr int kAxisX = kChartX + kChartW + 4;
constexpr int kXLabelsY = kChartY + kChartH + 2;
constexpr int kStatsY = 210;
constexpr int kStatRowH = 18;
constexpr int kStatCols = 4;
constexpr int kStatRows = 3;
constexpr int kStatW = UI_W / kStatCols;
constexpr int kGridLines = 4;
constexpr int kXLabels = 5;
constexpr uint32_t kIdleCloseMs = 120000;

lv_obj_t *s_root;
lv_obj_t *s_symbol;
lv_obj_t *s_name;
lv_obj_t *s_sub;
lv_obj_t *s_price;
lv_obj_t *s_change;
lv_obj_t *s_caption;
lv_obj_t *s_tabs[kRanges];
lv_obj_t *s_line;
lv_point_precise_t s_points[DETAIL_MAX_POINTS];
lv_obj_t *s_ylabels[kGridLines];
lv_obj_t *s_xlabels[kXLabels];
lv_obj_t *s_message;
lv_obj_t *s_stat_keys[kStatCols * kStatRows];
lv_obj_t *s_stat_vals[kStatCols * kStatRows];
lv_obj_t *s_hint;
lv_obj_t *s_status;

bool s_open;
AssetKind s_kind;
int s_index;
int s_count;
char s_key[32];
DetailRange s_range = DetailRange::M6;
uint32_t s_seen_version;
uint32_t s_last_input_ms;
bool s_return_pending;
AssetDetail s_detail;

void touch()
{
    s_last_input_ms = lv_tick_get();
}

lv_obj_t *dashed_hline(lv_obj_t *parent, int x, int y, int w)
{
    static lv_point_precise_t pts[2];
    pts[0] = {0, 0};
    pts[1] = {(lv_value_precise_t)(w - 1), 0};
    lv_obj_t *l = lv_line_create(parent);
    lv_line_set_points(l, pts, 2);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_style_line_width(l, 1, 0);
    lv_obj_set_style_line_color(l, UI_FG, 0);
    lv_obj_set_style_line_dash_width(l, 2, 0);
    lv_obj_set_style_line_dash_gap(l, 4, 0);
    return l;
}

void create_header()
{
    s_symbol = ui_label(s_root, &lv_font_montserrat_28);
    lv_obj_set_pos(s_symbol, 6, 0);
    s_name = ui_label(s_root, &lv_font_montserrat_14);
    lv_label_set_long_mode(s_name, LV_LABEL_LONG_MODE_DOTS);
    s_sub = ui_label(s_root, &lv_font_montserrat_12);
    lv_obj_set_pos(s_sub, 7, 29);

    s_change = ui_label(s_root, &lv_font_montserrat_16);
    ui_label_set_inverted(s_change, false);
    lv_obj_align(s_change, LV_ALIGN_TOP_RIGHT, -6, 6);
    s_price = ui_label(s_root, &lv_font_montserrat_20);
    s_caption = ui_label(s_root, &lv_font_montserrat_12);
    lv_obj_align(s_caption, LV_ALIGN_TOP_RIGHT, -6, 29);
}

void create_tabs()
{
    for (int i = 0; i < kRanges; i++) {
        s_tabs[i] = ui_label(s_root, &lv_font_montserrat_12);
        lv_label_set_text(s_tabs[i], detail_range_label((DetailRange)i));
        lv_obj_set_width(s_tabs[i], kTabW - 10);
        lv_obj_set_style_text_align(s_tabs[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(s_tabs[i], i * kTabW + 5, kTabsY);
        ui_label_set_inverted(s_tabs[i], false);
    }
    ui_hline(s_root, 0, kTabsY + 18, UI_W);
}

void create_chart()
{
    for (int i = 0; i < kGridLines; i++) {
        const int y = kChartY + i * (kChartH - 1) / (kGridLines - 1);
        if (i == kGridLines - 1) {
            ui_hline(s_root, kChartX, y, kChartW);
        } else {
            dashed_hline(s_root, kChartX, y, kChartW);
        }
        s_ylabels[i] = ui_label(s_root, &lv_font_montserrat_12);
        lv_obj_set_width(s_ylabels[i], UI_W - kAxisX - 2);
        lv_obj_set_pos(s_ylabels[i], kAxisX, y - 7);
    }
    for (int i = 0; i < kXLabels; i++) {
        s_xlabels[i] = ui_label(s_root, &lv_font_montserrat_12);
        lv_obj_set_width(s_xlabels[i], 64);
        const int cx = kChartX + i * (kChartW - 1) / (kXLabels - 1);
        if (i == 0) {
            lv_obj_set_pos(s_xlabels[i], kChartX, kXLabelsY);
        } else if (i == kXLabels - 1) {
            lv_obj_set_style_text_align(s_xlabels[i], LV_TEXT_ALIGN_RIGHT, 0);
            lv_obj_set_pos(s_xlabels[i], kChartX + kChartW - 64, kXLabelsY);
        } else {
            lv_obj_set_style_text_align(s_xlabels[i], LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_pos(s_xlabels[i], cx - 32, kXLabelsY);
        }
        ui_vline(s_root, cx, kChartY + kChartH - 4, 4);
    }

    s_line = lv_line_create(s_root);
    lv_obj_set_pos(s_line, kChartX, kChartY);
    lv_obj_set_size(s_line, kChartW, kChartH);
    lv_obj_set_style_line_width(s_line, 2, 0);
    lv_obj_set_style_line_color(s_line, UI_FG, 0);
    lv_obj_set_style_line_rounded(s_line, false, 0);

    s_message = ui_label(s_root, &lv_font_montserrat_16);
    lv_obj_set_style_bg_color(s_message, UI_BG, 0);
    lv_obj_set_style_bg_opa(s_message, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(s_message, 8, 0);
    lv_obj_align(s_message, LV_ALIGN_TOP_MID, -(UI_W - kChartW) / 2 + kChartX, kChartY + kChartH / 2 - 10);
}

void create_stats()
{
    ui_hline(s_root, 0, kStatsY - 3, UI_W);
    for (int c = 1; c < kStatCols; c++) {
        ui_vline(s_root, c * kStatW, kStatsY, kStatRowH * kStatRows - 2);
    }
    for (int r = 0; r < kStatRows; r++) {
        for (int c = 0; c < kStatCols; c++) {
            const int i = r * kStatCols + c;
            s_stat_keys[i] = ui_label(s_root, &lv_font_montserrat_12);
            lv_obj_set_pos(s_stat_keys[i], c * kStatW + 6, kStatsY + r * kStatRowH);
            s_stat_vals[i] = ui_label(s_root, &lv_font_montserrat_12);
            lv_obj_set_width(s_stat_vals[i], kStatW - 12);
            lv_obj_set_style_text_align(s_stat_vals[i], LV_TEXT_ALIGN_RIGHT, 0);
            lv_obj_set_pos(s_stat_vals[i], c * kStatW + 6, kStatsY + r * kStatRowH);
        }
    }
}

void create_footer()
{
    ui_hline(s_root, 0, UI_CONTENT_H - UI_FOOTER_H, UI_W);
    s_hint = ui_label(s_root, &lv_font_montserrat_12);
    lv_obj_align(s_hint, LV_ALIGN_BOTTOM_LEFT, 6, -1);
    s_status = ui_label(s_root, &lv_font_montserrat_12);
    lv_obj_align(s_status, LV_ALIGN_BOTTOM_RIGHT, -6, -1);
}

void set_stat(int i, const char *key, const char *value)
{
    lv_label_set_text(s_stat_keys[i], key);
    lv_label_set_text(s_stat_vals[i], value);
}

void fmt_num(char *out, size_t n, double v, const char *fmt = "%.2f")
{
    if (isnan(v)) {
        snprintf(out, n, "-");
    } else {
        snprintf(out, n, fmt, v);
    }
}

void fmt_px(char *out, size_t n, double v)
{
    if (isnan(v) || v <= 0) {
        snprintf(out, n, "-");
    } else {
        fmt_price(out, n, v);
    }
}

const Coin *find_coin(const AppState &st)
{
    for (int i = 0; i < st.n_coins; i++) {
        if (strcmp(st.coins[i].id, s_key) == 0) {
            return &st.coins[i];
        }
    }
    return nullptr;
}

void render_stock_stats(const AssetDetail &d)
{
    char b[24];
    fmt_px(b, sizeof(b), d.open);         set_stat(0, "Open", b);
    fmt_compact(b, sizeof(b), d.volume);  set_stat(1, "Vol", b);
    fmt_px(b, sizeof(b), d.high52);       set_stat(2, "52W H", b);
    fmt_num(b, sizeof(b), d.yield_pct > 0 ? d.yield_pct : NAN, "%.2f%%"); set_stat(3, "Yield", b);
    fmt_px(b, sizeof(b), d.high);         set_stat(4, "High", b);
    fmt_num(b, sizeof(b), d.pe);          set_stat(5, "P/E", b);
    fmt_px(b, sizeof(b), d.low52);        set_stat(6, "52W L", b);
    fmt_num(b, sizeof(b), d.beta);        set_stat(7, "Beta", b);
    fmt_px(b, sizeof(b), d.low);          set_stat(8, "Low", b);
    fmt_compact(b, sizeof(b), d.market_cap); set_stat(9, "Mkt Cap", b);
    fmt_compact(b, sizeof(b), d.avg_volume); set_stat(10, "Avg Vol", b);
    fmt_num(b, sizeof(b), d.eps);         set_stat(11, "EPS", b);
}

void render_coin_stats(const Coin *c)
{
    char b[24];
    const bool ok = c && c->valid;
    auto px = [&](double v) { fmt_px(b, sizeof(b), ok ? v : NAN); return b; };
    auto big = [&](double v) { fmt_compact(b, sizeof(b), ok ? v : NAN); return b; };
    auto pct = [&](double v) { fmt_num(b, sizeof(b), ok ? v : NAN, "%+.2f%%"); return b; };

    set_stat(0, "24h H", px(c ? c->high_24h : NAN));
    set_stat(1, "Vol", big(c ? c->volume : NAN));
    set_stat(2, "ATH", px(c ? c->ath : NAN));
    if (ok && c->rank) {
        snprintf(b, sizeof(b), "#%u", c->rank);
    } else {
        snprintf(b, sizeof(b), "-");
    }
    set_stat(3, "Rank", b);
    set_stat(4, "24h L", px(c ? c->low_24h : NAN));
    set_stat(5, "Mkt Cap", big(c ? c->market_cap : NAN));
    set_stat(6, "ATL", px(c ? c->atl : NAN));
    set_stat(7, "Supply", big(c ? c->supply : NAN));
    set_stat(8, "24h", pct(c ? c->change_pct : NAN));
    fmt_num(b, sizeof(b), ok && c->market_cap > 0 ? c->volume / c->market_cap * 100.0 : NAN,
            "%.2f%%");
    set_stat(9, "Vol/Cap", b);
    set_stat(10, "From ATH", pct(ok && c->ath > 0 ? (c->price - c->ath) / c->ath * 100.0 : NAN));
    set_stat(11, "7D", pct(ok && c->spark_n > 1 && c->spark[0] > 0
                               ? (c->spark[c->spark_n - 1] - c->spark[0]) / c->spark[0] * 100.0
                               : NAN));
}

void fmt_axis_time(char *out, size_t n, uint32_t ts, DetailRange range)
{
    const time_t t = ts;
    struct tm lt;
    localtime_r(&t, &lt);
    const char *fmt = "%b";
    switch (range) {
    case DetailRange::D1: fmt = "%H:%M"; break;
    case DetailRange::W1: fmt = "%a"; break;
    case DetailRange::M1:
    case DetailRange::M3: fmt = "%d %b"; break;
    case DetailRange::Y5: fmt = "%Y"; break;
    default: break;
    }
    strftime(out, n, fmt, &lt);
}

void render_chart(const AssetDetail &d)
{
    if (d.n < 2) {
        lv_line_set_points(s_line, s_points, 0);
        for (lv_obj_t *l : s_ylabels) {
            lv_label_set_text(l, "");
        }
        for (lv_obj_t *l : s_xlabels) {
            lv_label_set_text(l, "");
        }
        return;
    }
    float lo = d.close[0];
    float hi = d.close[0];
    for (int i = 1; i < d.n; i++) {
        lo = d.close[i] < lo ? d.close[i] : lo;
        hi = d.close[i] > hi ? d.close[i] : hi;
    }
    float span = hi - lo;
    if (span <= 0) {
        span = hi > 0 ? hi * 0.01f : 1;
    }
    hi += span * 0.06f;
    lo -= span * 0.06f;
    span = hi - lo;
    for (int i = 0; i < d.n; i++) {
        s_points[i].x = (lv_value_precise_t)(i * (kChartW - 1) / (d.n - 1));
        s_points[i].y = (lv_value_precise_t)((hi - d.close[i]) / span * (kChartH - 1));
    }
    lv_line_set_points(s_line, s_points, d.n);

    char b[24];
    for (int i = 0; i < kGridLines; i++) {
        fmt_price(b, sizeof(b), hi - span * i / (kGridLines - 1));
        lv_label_set_text(s_ylabels[i], b);
    }
    for (int i = 0; i < kXLabels; i++) {
        fmt_axis_time(b, sizeof(b), d.ts[i * (d.n - 1) / (kXLabels - 1)], d.range);
        lv_label_set_text(s_xlabels[i], b);
    }
}

void render_header(const AssetDetail &d, const AppState &st, const AppConfig &cfg)
{
    char b[48];
    const Coin *coin = s_kind == AssetKind::Crypto ? find_coin(st) : nullptr;
    if (coin) {
        lv_label_set_text(s_symbol, coin->symbol);
        lv_label_set_text(s_name, coin->name);
        char cur[8];
        strlcpy(cur, cfg.currency, sizeof(cur));
        for (char *p = cur; *p; p++) {
            *p = (char)toupper((unsigned char)*p);
        }
        lv_label_set_text_fmt(s_sub, "CoinGecko  " LV_SYMBOL_BULLET "  %s", cur);
    } else {
        lv_label_set_text(s_symbol, s_key);
        lv_label_set_text(s_name, d.name);
        if (d.exchange[0]) {
            lv_label_set_text_fmt(s_sub, "%s  " LV_SYMBOL_BULLET "  %s", d.exchange, d.currency);
        } else {
            lv_label_set_text(s_sub, "");
        }
    }

    double price = d.price;
    if (isnan(price) && coin && coin->valid) {
        price = coin->price;
    }
    if (isnan(price) && s_kind == AssetKind::Stock) {
        for (int i = 0; i < st.n_stocks; i++) {
            if (strcmp(st.stocks[i].symbol, s_key) == 0 && st.stocks[i].valid) {
                price = st.stocks[i].price;
            }
        }
    }
    const bool have_change = d.n > 1 && !d.loading;
    if (isnan(price)) {
        lv_label_set_text(s_price, "--");
    } else {
        fmt_price(b, sizeof(b), price);
        lv_label_set_text(s_price, b);
    }
    if (have_change) {
        fmt_change(b, sizeof(b), d.change_pct);
        lv_label_set_text(s_change, b);
        ui_label_set_inverted(s_change, d.change_pct < 0);
    } else {
        lv_label_set_text(s_change, "");
        ui_label_set_inverted(s_change, false);
    }
    lv_label_set_text(s_caption, detail_range_caption(s_range));

    lv_obj_update_layout(s_root);
    lv_obj_align_to(s_price, s_change, LV_ALIGN_OUT_LEFT_MID, have_change ? -6 : 0, 0);
    lv_obj_update_layout(s_root);
    const int name_x = lv_obj_get_x(s_symbol) + lv_obj_get_width(s_symbol) + 8;
    const int name_w = lv_obj_get_x(s_price) - name_x - 8;
    lv_obj_set_pos(s_name, name_x, 12);
    lv_obj_set_width(s_name, name_w > 20 ? name_w : 20);
}

void render_tabs()
{
    for (int i = 0; i < kRanges; i++) {
        ui_label_set_inverted(s_tabs[i], i == (int)s_range);
    }
}

void render_status(const AssetDetail &d, const AppConfig &cfg)
{
    lv_label_set_text_fmt(s_hint, "%d/%d   BOOT range  " LV_SYMBOL_BULLET "  hold next   KEY back",
                          s_index + 1, s_count);
    char clock[16];
    fmt_clock(clock, sizeof(clock), d.fetched, cfg.clock_12h);
    if (d.loading) {
        lv_label_set_text(s_status, "Loading...");
    } else if (d.rate_limited) {
        lv_label_set_text(s_status, "Rate limited");
    } else if (d.error) {
        lv_label_set_text(s_status, "Fetch failed");
    } else {
        lv_label_set_text_fmt(s_status, "Updated %s", clock);
    }

    const char *msg = "";
    if (d.n < 2) {
        if (d.loading) {
            msg = "Loading chart...";
        } else if (d.rate_limited) {
            msg = "Rate limited - try again soon";
        } else if (d.error) {
            msg = "No chart data";
        }
    }
    lv_label_set_text(s_message, msg);
    lv_obj_set_hidden(s_message, msg[0] == 0);
}

void request(bool force)
{
    detail_request(s_kind, s_key, s_range, force);
}

bool key_for(const AppState &st, int index, char *out, size_t n)
{
    if (s_kind == AssetKind::Stock) {
        if (index < 0 || index >= st.n_stocks) {
            return false;
        }
        strlcpy(out, st.stocks[index].symbol, n);
    } else {
        if (index < 0 || index >= st.n_coins) {
            return false;
        }
        strlcpy(out, st.coins[index].id, n);
    }
    return out[0] != 0;
}

}  // namespace

void detail_view_create(lv_obj_t *screen)
{
    s_root = ui_box(screen, 0, UI_BAR_H, UI_W, UI_CONTENT_H);
    lv_obj_set_style_bg_color(s_root, UI_BG, 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    create_header();
    create_tabs();
    create_chart();
    create_stats();
    create_footer();
    lv_obj_set_hidden(s_root, true);
}

void detail_view_open(AssetKind kind, int index, const AppState &st)
{
    s_kind = kind;
    if (!key_for(st, index, s_key, sizeof(s_key))) {
        return;
    }
    s_index = index;
    s_count = kind == AssetKind::Stock ? st.n_stocks : st.n_coins;
    s_open = true;
    s_seen_version = 0;
    touch();
    lv_obj_set_hidden(s_root, false);
    lv_obj_move_foreground(s_root);
    render_tabs();
    request(false);
}

void detail_view_close(void)
{
    if (!s_open) {
        return;
    }
    s_open = false;
    s_return_pending = true;
    lv_obj_set_hidden(s_root, true);
}

bool detail_view_is_open(void)
{
    return s_open;
}

void detail_view_next_range(void)
{
    s_range = (DetailRange)(((int)s_range + 1) % kRanges);
    touch();
    render_tabs();
    request(false);
}

void detail_view_next_asset(const AppState &st)
{
    s_count = s_kind == AssetKind::Stock ? st.n_stocks : st.n_coins;
    if (s_count == 0) {
        detail_view_close();
        return;
    }
    s_index = (s_index + 1) % s_count;
    if (!key_for(st, s_index, s_key, sizeof(s_key))) {
        detail_view_close();
        return;
    }
    touch();
    request(false);
}

void detail_view_refresh(void)
{
    touch();
    request(true);
}

void detail_view_update(const AppState &st, const AppConfig &cfg, uint32_t changes)
{
    if (!s_open) {
        return;
    }
    if (lv_tick_elaps(s_last_input_ms) > kIdleCloseMs) {
        detail_view_close();
        return;
    }
    const uint32_t v = detail_get(&s_detail);
    const bool fresh = v != s_seen_version;
    if (!fresh && !(changes & (CH_STOCKS | CH_COINS | CH_CONFIG | CH_SYSTEM))) {
        return;
    }
    s_seen_version = v;
    if (strcmp(s_detail.key, s_key) != 0) {
        return;
    }
    if (fresh) {
        render_chart(s_detail);
    }
    render_header(s_detail, st, cfg);
    render_status(s_detail, cfg);
    if (s_kind == AssetKind::Stock) {
        render_stock_stats(s_detail);
    } else {
        render_coin_stats(find_coin(st));
    }
}

bool detail_view_take_return(AssetKind kind, int *index)
{
    if (!s_return_pending || s_kind != kind) {
        return false;
    }
    s_return_pending = false;
    *index = s_index;
    return true;
}
