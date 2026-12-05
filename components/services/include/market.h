#pragma once

#include "app_state.h"
#include "http_fetch.h"

// Starts the background task that refreshes stock and crypto prices.
void market_start(void);
// Requests an immediate refresh of all data sources.
void market_request_refresh(void);

struct YahooQuote {
    bool ok;
    double price;
    float change_pct;
};

// Yahoo back end. Both return the HTTP status (200 on success, 429 when rate limited, -1 on
// transport or parse errors).
// Fetches up to 20 symbols in one request; fills the entries of `out` it finds.
int yahoo_fetch_batch(HttpFetcher &http, const char (*symbols)[16], int n, YahooQuote *out);
int yahoo_fetch_quote(HttpFetcher &http, const char *symbol, YahooQuote *out);
// Fills `out[0..n)` (matched by coin id). Returns the number of coins updated, or -1 on failure.
int coingecko_fetch(HttpFetcher &http, const char (*ids)[32], int n, const char *currency, Coin *out);
