#pragma once

#include "app_state.h"
#include "detail_store.h"
#include "http_fetch.h"

// Starts the background task that refreshes stock and crypto prices.
void market_start(void);
// Requests an immediate refresh of all data sources.
void market_request_refresh(void);
// Wakes the market task so it picks up a pending detail request.
void market_wake(void);

struct YahooQuote {
    bool ok;
    double price;
    float change_pct;
};

struct YahooFundamentals {
    bool ok;
    char name[48];
    double open, avg_volume, market_cap, pe, beta, eps, yield_pct;
};

// Yahoo back end. All return the HTTP status (200 on success, 429 when rate limited, -1 on
// transport or parse errors).
// Fetches up to 20 symbols in one request; fills the entries of `out` it finds.
int yahoo_fetch_batch(HttpFetcher &http, const char (*symbols)[16], int n, YahooQuote *out);
int yahoo_fetch_quote(HttpFetcher &http, const char *symbol, YahooQuote *out);
// Fills the chart, price, name and day stats of `d`.
int yahoo_fetch_history(HttpFetcher &http, const char *symbol, DetailRange range, AssetDetail *d);
int yahoo_fetch_fundamentals(const char *symbol, YahooFundamentals *out);

// Fills `out[0..n)` (matched by coin id). Returns the number of coins updated, or -1 on failure.
int coingecko_fetch(HttpFetcher &http, const char (*ids)[32], int n, const char *currency, Coin *out);
// Fills the chart, price and range change of `d`. Returns the HTTP status.
int coingecko_fetch_history(HttpFetcher &http, const char *id, const char *currency,
                            DetailRange range, AssetDetail *d);
