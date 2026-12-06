#include "detail_store.h"

#include <math.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "market.h"

static SemaphoreHandle_t s_mutex;
static AssetDetail s_detail;
static DetailRequest s_pending;
static bool s_has_pending;
static uint32_t s_next_id = 1;
static uint32_t s_version;

static const char *kLabels[] = {"1D", "1W", "1M", "3M", "6M", "YTD", "1Y", "5Y"};
static const char *kCaptions[] = {"Today",          "Past Week",    "Past Month", "Past 3 Months",
                                  "Past 6 Months",  "Year to Date", "Past Year",  "Past 5 Years"};

const char *detail_range_label(DetailRange r)
{
    return kLabels[(int)r];
}

const char *detail_range_caption(DetailRange r)
{
    return kCaptions[(int)r];
}

static void lock()
{
    if (!s_mutex) {
        s_mutex = xSemaphoreCreateMutex();
    }
    xSemaphoreTake(s_mutex, portMAX_DELAY);
}

static void unlock()
{
    xSemaphoreGive(s_mutex);
}

uint32_t detail_request(AssetKind kind, const char *key, DetailRange range, bool force)
{
    lock();
    const bool same_asset = s_detail.kind == kind && strcmp(s_detail.key, key) == 0;
    s_pending.id = s_next_id++;
    s_pending.kind = kind;
    strlcpy(s_pending.key, key, sizeof(s_pending.key));
    s_pending.range = range;
    s_pending.force = force;
    s_has_pending = true;

    if (!same_asset) {
        memset(&s_detail, 0, sizeof(s_detail));
        s_detail.kind = kind;
        strlcpy(s_detail.key, key, sizeof(s_detail.key));
        s_detail.price = NAN;
        s_detail.open = s_detail.high = s_detail.low = s_detail.volume = NAN;
        s_detail.avg_volume = s_detail.high52 = s_detail.low52 = NAN;
        s_detail.market_cap = s_detail.pe = s_detail.beta = s_detail.eps = s_detail.yield_pct = NAN;
    }
    // Keep the old chart visible until the new range arrives.
    s_detail.request_id = s_pending.id;
    s_detail.range = range;
    s_detail.loading = true;
    s_detail.error = false;
    s_detail.rate_limited = false;
    s_version++;
    const uint32_t id = s_pending.id;
    unlock();
    market_wake();
    return id;
}

uint32_t detail_get(AssetDetail *out)
{
    lock();
    *out = s_detail;
    const uint32_t v = s_version;
    unlock();
    return v;
}

bool detail_take_pending(DetailRequest *out)
{
    lock();
    const bool has = s_has_pending;
    if (has) {
        *out = s_pending;
        s_has_pending = false;
    }
    unlock();
    return has;
}

void detail_set_points(AssetDetail *d, const float *v, const uint32_t *ts, int n)
{
    const int out_n = n < DETAIL_MAX_POINTS ? n : DETAIL_MAX_POINTS;
    for (int o = 0; o < out_n; o++) {
        const int i = out_n > 1 ? (int)((int64_t)o * (n - 1) / (out_n - 1)) : 0;
        d->close[o] = v[i];
        d->ts[o] = ts[i];
    }
    d->n = (uint16_t)out_n;
}

void detail_publish(const AssetDetail &d)
{
    lock();
    if (d.request_id == s_detail.request_id) {
        s_detail = d;
        s_version++;
    }
    unlock();
}
