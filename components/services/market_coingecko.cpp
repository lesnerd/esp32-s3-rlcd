#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>

#include "market.h"

static const char *TAG = "coingecko";

static double number_or_nan(const cJSON *obj, const char *key)
{
    const cJSON *it = cJSON_GetObjectItem(obj, key);
    return cJSON_IsNumber(it) ? it->valuedouble : NAN;
}

static void downsample(const cJSON *prices, Coin *coin)
{
    const int n = cJSON_GetArraySize(prices);
    coin->spark_n = 0;
    if (n < 2) {
        return;
    }
    const int out_n = n < SPARK_POINTS ? n : SPARK_POINTS;
    const cJSON *it = prices->child;
    int idx = 0;
    for (int o = 0; o < out_n; o++) {
        const int end = (int)((int64_t)(o + 1) * n / out_n);
        double sum = 0;
        int cnt = 0;
        for (; idx < end && it; idx++, it = it->next) {
            if (cJSON_IsNumber(it)) {
                sum += it->valuedouble;
                cnt++;
            }
        }
        coin->spark[o] = cnt ? (float)(sum / cnt) : (o ? coin->spark[o - 1] : 0);
    }
    coin->spark_n = out_n;
}

int coingecko_fetch(HttpFetcher &http, const char (*ids)[32], int n, const char *currency, Coin *out)
{
    if (n == 0) {
        return 0;
    }
    char url[640];
    int len = snprintf(url, sizeof(url),
                       "https://api.coingecko.com/api/v3/coins/markets?vs_currency=%s"
                       "&sparkline=true&price_change_percentage=24h&ids=",
                       currency);
    for (int i = 0; i < n && len < (int)sizeof(url) - 34; i++) {
        len += snprintf(url + len, sizeof(url) - len, "%s%s", i ? "," : "", ids[i]);
    }
    const int status = http.get(url);
    if (status != 200) {
        ESP_LOGW(TAG, "HTTP %d", status);
        return -1;
    }
    cJSON *root = cJSON_Parse(http.body());
    if (!cJSON_IsArray(root)) {
        ESP_LOGW(TAG, "unexpected response");
        cJSON_Delete(root);
        return -1;
    }
    int updated = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, root) {
        const cJSON *id = cJSON_GetObjectItem(item, "id");
        if (!cJSON_IsString(id)) {
            continue;
        }
        for (int i = 0; i < n; i++) {
            if (strcmp(ids[i], id->valuestring) != 0) {
                continue;
            }
            Coin &c = out[i];
            const cJSON *sym = cJSON_GetObjectItem(item, "symbol");
            const cJSON *price = cJSON_GetObjectItem(item, "current_price");
            const cJSON *chg = cJSON_GetObjectItem(item, "price_change_percentage_24h");
            if (!cJSON_IsNumber(price)) {
                break;
            }
            strlcpy(c.id, ids[i], sizeof(c.id));
            if (cJSON_IsString(sym)) {
                strlcpy(c.symbol, sym->valuestring, sizeof(c.symbol));
                for (char *p = c.symbol; *p; p++) {
                    *p = (char)toupper((unsigned char)*p);
                }
            }
            c.price = price->valuedouble;
            c.change_pct = cJSON_IsNumber(chg) ? (float)chg->valuedouble : 0.0f;
            const cJSON *name = cJSON_GetObjectItem(item, "name");
            if (cJSON_IsString(name)) {
                strlcpy(c.name, name->valuestring, sizeof(c.name));
            }
            const double rank = number_or_nan(item, "market_cap_rank");
            c.rank = isnan(rank) ? 0 : (uint16_t)rank;
            c.market_cap = number_or_nan(item, "market_cap");
            c.volume = number_or_nan(item, "total_volume");
            c.high_24h = number_or_nan(item, "high_24h");
            c.low_24h = number_or_nan(item, "low_24h");
            c.ath = number_or_nan(item, "ath");
            c.atl = number_or_nan(item, "atl");
            c.supply = number_or_nan(item, "circulating_supply");
            downsample(cJSON_GetObjectItem(cJSON_GetObjectItem(item, "sparkline_in_7d"), "price"), &c);
            c.valid = true;
            c.stale = false;
            updated++;
            break;
        }
    }
    cJSON_Delete(root);
    return updated;
}

static int range_days(DetailRange range)
{
    switch (range) {
    case DetailRange::D1: return 1;
    case DetailRange::W1: return 7;
    case DetailRange::M1: return 30;
    case DetailRange::M3: return 90;
    case DetailRange::M6: return 180;
    case DetailRange::Y1: return 365;
    case DetailRange::Y5: return 1825;
    case DetailRange::YTD: {
        const time_t now = time(nullptr);
        struct tm lt;
        localtime_r(&now, &lt);
        return lt.tm_yday + 1;
    }
    default: return 1;
    }
}

int coingecko_fetch_history(HttpFetcher &http, const char *id, const char *currency,
                            DetailRange range, AssetDetail *d)
{
    char url[200];
    snprintf(url, sizeof(url),
             "https://api.coingecko.com/api/v3/coins/%s/market_chart?vs_currency=%s&days=%d", id,
             currency, range_days(range));
    const int status = http.get(url);
    if (status != 200) {
        ESP_LOGW(TAG, "%s history: HTTP %d", id, status);
        return status;
    }
    cJSON *root = cJSON_Parse(http.body());
    const cJSON *prices = cJSON_GetObjectItem(root, "prices");
    const int total = cJSON_GetArraySize(prices);
    float *v = (float *)heap_caps_malloc(sizeof(float) * (total + 1), MALLOC_CAP_SPIRAM);
    uint32_t *ts = (uint32_t *)heap_caps_malloc(sizeof(uint32_t) * (total + 1), MALLOC_CAP_SPIRAM);
    int n = 0;
    const cJSON *pt;
    cJSON_ArrayForEach(pt, prices) {
        const cJSON *t = cJSON_GetArrayItem(pt, 0);
        const cJSON *p = cJSON_GetArrayItem(pt, 1);
        if (cJSON_IsNumber(t) && cJSON_IsNumber(p)) {
            ts[n] = (uint32_t)(t->valuedouble / 1000.0);
            v[n] = (float)p->valuedouble;
            n++;
        }
    }
    cJSON_Delete(root);
    if (n > 1) {
        d->price = v[n - 1];
        d->change_pct = v[0] > 0 ? (float)((v[n - 1] - v[0]) / v[0] * 100.0) : 0.0f;
    }
    detail_set_points(d, v, ts, n);
    heap_caps_free(v);
    heap_caps_free(ts);
    ESP_LOGI(TAG, "%s %dd: %d points", id, range_days(range), n);
    return n > 1 ? 200 : -1;
}
