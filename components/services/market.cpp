#include "market.h"

#include <math.h>
#include <string.h>
#include <time.h>
#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config_store.h"
#include "wifi_mgr.h"

static const char *TAG = "market";
static TaskHandle_t s_task;
static volatile bool s_refresh_requested = true;

static void *psram_malloc(size_t sz)
{
    void *p = heap_caps_malloc(sz, MALLOC_CAP_SPIRAM);
    return p ? p : malloc(sz);
}

static int64_t now_s(void)
{
    return esp_timer_get_time() / 1000000;
}

// Keeps existing values for symbols/coins that are still configured.
static void sync_lists(const AppConfig &cfg)
{
    AppState &st = app_state_lock();
    Quote old_q[MAX_STOCKS];
    memcpy(old_q, st.stocks, sizeof(old_q));
    const int old_nq = st.n_stocks;
    memset(st.stocks, 0, sizeof(st.stocks));
    for (int i = 0; i < cfg.n_stocks; i++) {
        strlcpy(st.stocks[i].symbol, cfg.stocks[i], sizeof(st.stocks[i].symbol));
        for (int j = 0; j < old_nq; j++) {
            if (strcmp(old_q[j].symbol, cfg.stocks[i]) == 0) {
                st.stocks[i] = old_q[j];
            }
        }
    }
    st.n_stocks = cfg.n_stocks;

    static Coin old_c[MAX_COINS];
    memcpy(old_c, st.coins, sizeof(old_c));
    const int old_nc = st.n_coins;
    memset(st.coins, 0, sizeof(st.coins));
    for (int i = 0; i < cfg.n_coins; i++) {
        strlcpy(st.coins[i].id, cfg.coins[i], sizeof(st.coins[i].id));
        strlcpy(st.coins[i].symbol, cfg.coins[i], sizeof(st.coins[i].symbol));
        for (int j = 0; j < old_nc; j++) {
            if (strcmp(old_c[j].id, cfg.coins[i]) == 0) {
                st.coins[i] = old_c[j];
            }
        }
    }
    st.n_coins = cfg.n_coins;
    app_state_unlock(CH_STOCKS | CH_COINS);
}

static void set_refreshing(bool on)
{
    AppState &st = app_state_lock();
    st.refreshing = on;
    app_state_unlock(CH_STOCKS | CH_COINS);
}

static void apply_fundamentals(const char *symbol, bool force, AssetDetail *d)
{
    static char cached_symbol[16];
    static int64_t cached_at;
    static YahooFundamentals cached;
    const int64_t t = now_s();
    const int64_t max_age = cached.ok ? 1800 : 600;
    if (force || strcmp(cached_symbol, symbol) != 0 || t - cached_at > max_age) {
        yahoo_fetch_fundamentals(symbol, &cached);
        strlcpy(cached_symbol, symbol, sizeof(cached_symbol));
        cached_at = t;
    }
    if (!cached.ok) {
        return;
    }
    if (!isnan(cached.open)) {
        d->open = cached.open;
    }
    if (cached.name[0]) {
        strlcpy(d->name, cached.name, sizeof(d->name));
    }
    d->avg_volume = cached.avg_volume;
    d->market_cap = cached.market_cap;
    d->pe = cached.pe;
    d->beta = cached.beta;
    d->eps = cached.eps;
    d->yield_pct = cached.yield_pct;
}

static void fetch_detail(const DetailRequest &req, const AppConfig &cfg)
{
    auto *d = (AssetDetail *)heap_caps_calloc(1, sizeof(AssetDetail), MALLOC_CAP_SPIRAM);
    detail_get(d);
    if (d->request_id != req.id) {
        heap_caps_free(d);
        return;
    }
    int status = -1;
    if (wifi_mgr_connected()) {
        if (req.kind == AssetKind::Stock) {
            HttpFetcher http(128 * 1024);
            status = yahoo_fetch_history(http, req.key, req.range, d);
            if (status != 429) {
                apply_fundamentals(req.key, req.force, d);
            }
        } else {
            HttpFetcher http(320 * 1024);
            status = coingecko_fetch_history(http, req.key, cfg.currency, req.range, d);
        }
    }
    d->loading = false;
    d->error = status != 200;
    d->rate_limited = status == 429;
    if (d->error) {
        d->n = 0;
    } else {
        d->fetched = time(nullptr);
    }
    detail_publish(*d);
    heap_caps_free(d);
}

static void service_detail(const AppConfig &cfg)
{
    DetailRequest req;
    while (detail_take_pending(&req)) {
        fetch_detail(req, cfg);
    }
}

static bool fetch_stocks(const AppConfig &cfg)
{
    HttpFetcher http(64 * 1024);
    YahooQuote quotes[MAX_STOCKS] = {};
    int status = cfg.n_stocks ? yahoo_fetch_batch(http, cfg.stocks, cfg.n_stocks, quotes) : 200;

    // Fall back to one request per missing symbol, spaced out, and stop on rate limiting.
    for (int i = 0; i < cfg.n_stocks && status != 429; i++) {
        if (quotes[i].ok) {
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(1500));
        service_detail(cfg);
        status = yahoo_fetch_quote(http, cfg.stocks[i], &quotes[i]);
    }
    if (status == 429) {
        ESP_LOGW(TAG, "Yahoo rate limit hit, backing off");
    }

    int ok_count = 0;
    AppState &st = app_state_lock();
    for (int i = 0; i < cfg.n_stocks; i++) {
        ok_count += quotes[i].ok;
        for (int j = 0; j < st.n_stocks; j++) {
            Quote &q = st.stocks[j];
            if (strcmp(q.symbol, cfg.stocks[i]) != 0) {
                continue;
            }
            if (quotes[i].ok) {
                q.price = quotes[i].price;
                q.change_pct = quotes[i].change_pct;
                q.valid = true;
                q.stale = false;
            } else {
                q.stale = true;
            }
        }
    }
    if (ok_count > 0) {
        st.stocks_updated = time(nullptr);
    }
    st.stocks_error = cfg.n_stocks > 0 && ok_count == 0;
    app_state_unlock(CH_STOCKS);
    ESP_LOGI(TAG, "stocks: %d/%d updated", ok_count, cfg.n_stocks);
    return status != 429 && (cfg.n_stocks == 0 || ok_count > 0);
}

static bool fetch_coins(const AppConfig &cfg)
{
    HttpFetcher http(96 * 1024);
    static Coin coins[MAX_COINS];
    memset(coins, 0, sizeof(coins));
    const int updated = coingecko_fetch(http, cfg.coins, cfg.n_coins, cfg.currency, coins);

    AppState &st = app_state_lock();
    for (int j = 0; j < st.n_coins; j++) {
        Coin &dst = st.coins[j];
        bool found = false;
        for (int i = 0; i < cfg.n_coins; i++) {
            if (coins[i].valid && strcmp(coins[i].id, dst.id) == 0) {
                dst = coins[i];
                found = true;
            }
        }
        if (!found) {
            dst.stale = true;
        }
    }
    if (updated > 0) {
        st.coins_updated = time(nullptr);
    }
    st.coins_error = updated < 0;
    app_state_unlock(CH_COINS);
    ESP_LOGI(TAG, "coins: %d/%d updated", updated, cfg.n_coins);
    return updated >= 0;
}

static int64_t backoff_delay(uint16_t interval_s, int failures)
{
    if (failures == 0) {
        return interval_s;
    }
    // 30 s, 60 s, 120 s ... capped at 15 minutes.
    const int64_t d = 30LL << (failures > 5 ? 5 : failures - 1);
    return d > 900 ? 900 : d;
}

static void market_task(void *)
{
    uint32_t seen_version = 0;
    int64_t next_stocks = 0;
    int64_t next_coins = 0;
    int stock_failures = 0;
    int coin_failures = 0;
    AppConfig cfg = config_get();

    for (;;) {
        const uint32_t v = config_version();
        if (v != seen_version) {
            seen_version = v;
            const AppConfig fresh = config_get();
            const bool lists_changed =
                memcmp(fresh.stocks, cfg.stocks, sizeof(cfg.stocks)) != 0 ||
                fresh.n_stocks != cfg.n_stocks ||
                memcmp(fresh.coins, cfg.coins, sizeof(cfg.coins)) != 0 ||
                fresh.n_coins != cfg.n_coins || strcmp(fresh.currency, cfg.currency) != 0;
            const bool first = next_stocks == 0 && next_coins == 0;
            if (strcmp(fresh.currency, cfg.currency) != 0) {
                AppState &st = app_state_lock();
                for (int i = 0; i < st.n_coins; i++) {
                    st.coins[i].valid = false;
                }
                app_state_unlock(CH_COINS);
            }
            cfg = fresh;
            sync_lists(cfg);
            if (lists_changed || first) {
                s_refresh_requested = true;
            }
        }

        service_detail(cfg);
        if (wifi_mgr_connected()) {
            const bool forced = s_refresh_requested;
            s_refresh_requested = false;
            const int64_t t = now_s();
            const bool do_stocks = forced || t >= next_stocks;
            const bool do_coins = forced || t >= next_coins;
            if (do_stocks || do_coins) {
                set_refreshing(true);
            }
            if (do_coins) {
                service_detail(cfg);
                coin_failures = fetch_coins(cfg) ? 0 : coin_failures + 1;
                next_coins = now_s() + backoff_delay(cfg.crypto_refresh_s, coin_failures);
            }
            if (do_stocks) {
                stock_failures = fetch_stocks(cfg) ? 0 : stock_failures + 1;                next_stocks = now_s() + backoff_delay(cfg.stock_refresh_s, stock_failures);
            }
            if (do_stocks || do_coins) {
                set_refreshing(false);
                ESP_LOGI(TAG, "free heap: internal %u, psram %u",
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
            }
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
    }
}

void market_start(void)
{
    cJSON_Hooks hooks = {psram_malloc, free};
    cJSON_InitHooks(&hooks);
    xTaskCreatePinnedToCore(market_task, "market", 12288, nullptr, 4, &s_task, 1);
}

void market_request_refresh(void)
{
    s_refresh_requested = true;
    market_wake();
}

void market_wake(void)
{
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}
