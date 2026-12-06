#pragma once

#include <stdint.h>
#include <time.h>

#define DETAIL_MAX_POINTS 200

enum class AssetKind : uint8_t { Stock, Crypto };
enum class DetailRange : uint8_t { D1, W1, M1, M3, M6, YTD, Y1, Y5, Count };

const char *detail_range_label(DetailRange r);    // "6M"
const char *detail_range_caption(DetailRange r);  // "Past 6 Months"

// Price history and stats for one asset, fetched on demand by the market task.
// Unknown numeric fields are NAN.
struct AssetDetail {
    uint32_t request_id;
    AssetKind kind;
    char key[32];  // Yahoo symbol or CoinGecko id
    DetailRange range;
    bool loading;
    bool error;
    bool rate_limited;

    char name[48];
    char exchange[24];
    char currency[8];
    double price;
    float change_pct;  // over the selected range

    uint16_t n;
    float close[DETAIL_MAX_POINTS];
    uint32_t ts[DETAIL_MAX_POINTS];  // unix seconds

    double open, high, low, volume, avg_volume, high52, low52;
    double market_cap, pe, beta, eps, yield_pct;
    time_t fetched;
};

struct DetailRequest {
    uint32_t id;
    AssetKind kind;
    char key[32];
    DetailRange range;
    bool force;
};

// UI side: starts loading a detail view and returns its request id.
uint32_t detail_request(AssetKind kind, const char *key, DetailRange range, bool force);
// Copies the current detail into `out` and returns a version that changes on every update.
uint32_t detail_get(AssetDetail *out);

// Market task side.
bool detail_take_pending(DetailRequest *out);
// Publishes a result if it still matches the latest request.
void detail_publish(const AssetDetail &d);
// Stores `n` samples into `d`, thinning them evenly to DETAIL_MAX_POINTS (keeps both ends).
void detail_set_points(AssetDetail *d, const float *v, const uint32_t *ts, int n);
