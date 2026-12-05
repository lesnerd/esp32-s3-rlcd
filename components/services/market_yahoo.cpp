#include <stdio.h>
#include <string.h>
#include <cJSON.h>
#include <esp_log.h>

#include "market.h"

static const char *TAG = "yahoo";

static double number(const cJSON *obj, const char *key)
{
    const cJSON *it = cJSON_GetObjectItem(obj, key);
    return cJSON_IsNumber(it) ? it->valuedouble : 0;
}

static size_t url_encode_symbol(char *out, size_t n, const char *symbol)
{
    size_t e = 0;
    for (const char *p = symbol; *p && e + 4 < n; p++) {
        if (*p == '^' || *p == '=') {
            e += snprintf(out + e, n - e, "%%%02X", (unsigned char)*p);
        } else {
            out[e++] = *p;
        }
    }
    out[e] = 0;
    return e;
}

// Reads price and day change from a chart/spark "meta" object.
static bool parse_meta(const cJSON *meta, YahooQuote *q)
{
    if (!meta) {
        return false;
    }
    const double p = number(meta, "regularMarketPrice");
    double prev = number(meta, "regularMarketPreviousClose");
    if (prev <= 0) {
        prev = number(meta, "previousClose");
    }
    if (prev <= 0) {
        prev = number(meta, "chartPreviousClose");
    }
    if (p <= 0) {
        return false;
    }
    q->price = p;
    q->change_pct = prev > 0 ? (float)((p - prev) / prev * 100.0) : 0.0f;
    q->ok = true;
    return true;
}

int yahoo_fetch_quote(HttpFetcher &http, const char *symbol, YahooQuote *out)
{
    char encoded[48];
    url_encode_symbol(encoded, sizeof(encoded), symbol);
    char url[160];
    snprintf(url, sizeof(url),
             "https://query1.finance.yahoo.com/v8/finance/chart/%s?interval=1d&range=1d", encoded);
    const int status = http.get(url);
    if (status != 200) {
        ESP_LOGW(TAG, "%s: HTTP %d", symbol, status);
        return status;
    }
    cJSON *root = cJSON_Parse(http.body());
    const cJSON *result = cJSON_GetArrayItem(
        cJSON_GetObjectItem(cJSON_GetObjectItem(root, "chart"), "result"), 0);
    const bool ok = parse_meta(cJSON_GetObjectItem(result, "meta"), out);
    cJSON_Delete(root);
    if (!ok) {
        ESP_LOGW(TAG, "%s: unexpected response", symbol);
        return -1;
    }
    return 200;
}

int yahoo_fetch_batch(HttpFetcher &http, const char (*symbols)[16], int n, YahooQuote *out)
{
    char url[640];
    size_t len = snprintf(url, sizeof(url), "https://query1.finance.yahoo.com/v8/finance/spark?symbols=");
    for (int i = 0; i < n && len + 40 < sizeof(url); i++) {
        if (i) {
            url[len++] = ',';
        }
        len += url_encode_symbol(url + len, sizeof(url) - len, symbols[i]);
    }
    snprintf(url + len, sizeof(url) - len, "&range=1d&interval=1d");

    const int status = http.get(url);
    if (status != 200) {
        ESP_LOGW(TAG, "batch: HTTP %d", status);
        return status;
    }
    cJSON *root = cJSON_Parse(http.body());
    const cJSON *results = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "spark"), "result");
    int filled = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, results) {
        const cJSON *sym = cJSON_GetObjectItem(item, "symbol");
        if (!cJSON_IsString(sym)) {
            continue;
        }
        const cJSON *meta = cJSON_GetObjectItem(
            cJSON_GetArrayItem(cJSON_GetObjectItem(item, "response"), 0), "meta");
        for (int i = 0; i < n; i++) {
            if (!out[i].ok && strcasecmp(symbols[i], sym->valuestring) == 0 && parse_meta(meta, &out[i])) {
                filled++;
                break;
            }
        }
    }
    cJSON_Delete(root);
    ESP_LOGI(TAG, "batch: %d/%d symbols", filled, n);
    return 200;
}
