#include <math.h>
#include <stdio.h>
#include <string.h>
#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "market.h"

static const char *TAG = "yahoo";

static double number(const cJSON *obj, const char *key)
{
    const cJSON *it = cJSON_GetObjectItem(obj, key);
    return cJSON_IsNumber(it) ? it->valuedouble : 0;
}

static double number_or_nan(const cJSON *obj, const char *key)
{
    const cJSON *it = cJSON_GetObjectItem(obj, key);
    return cJSON_IsNumber(it) ? it->valuedouble : NAN;
}

// quoteSummary wraps numbers as {"raw": 1.23, "fmt": "1.23"}.
static double raw_or_nan(const cJSON *obj, const char *key)
{
    return number_or_nan(cJSON_GetObjectItem(obj, key), "raw");
}

static void copy_string(char *dst, size_t n, const cJSON *obj, const char *key)
{
    const cJSON *it = cJSON_GetObjectItem(obj, key);
    if (cJSON_IsString(it) && it->valuestring[0]) {
        strlcpy(dst, it->valuestring, n);
    }
}

static size_t url_encode(char *out, size_t n, const char *s, const char *unsafe)
{
    size_t e = 0;
    for (const char *p = s; *p && e + 4 < n; p++) {
        if (strchr(unsafe, *p)) {
            e += snprintf(out + e, n - e, "%%%02X", (unsigned char)*p);
        } else {
            out[e++] = *p;
        }
    }
    out[e] = 0;
    return e;
}

static size_t url_encode_symbol(char *out, size_t n, const char *symbol)
{
    return url_encode(out, n, symbol, "^=");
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

// Newer spark responses are a map of symbol -> {close: [...], previousClose, chartPreviousClose}.
static bool parse_spark_entry(const cJSON *entry, YahooQuote *q)
{
    double p = 0;
    const cJSON *c;
    cJSON_ArrayForEach(c, cJSON_GetObjectItem(entry, "close")) {
        if (cJSON_IsNumber(c)) {
            p = c->valuedouble;
        }
    }
    double prev = number(entry, "previousClose");
    if (prev <= 0) {
        prev = number(entry, "chartPreviousClose");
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

static int match_symbol(const char (*symbols)[16], int n, const YahooQuote *out, const char *sym)
{
    for (int i = 0; i < n; i++) {
        if (!out[i].ok && strcasecmp(symbols[i], sym) == 0) {
            return i;
        }
    }
    return -1;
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
    int filled = 0;
    const cJSON *results = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "spark"), "result");
    const cJSON *item;
    if (results) {
        cJSON_ArrayForEach(item, results) {
            const cJSON *sym = cJSON_GetObjectItem(item, "symbol");
            if (!cJSON_IsString(sym)) {
                continue;
            }
            const cJSON *meta = cJSON_GetObjectItem(
                cJSON_GetArrayItem(cJSON_GetObjectItem(item, "response"), 0), "meta");
            const int i = match_symbol(symbols, n, out, sym->valuestring);
            if (i >= 0 && parse_meta(meta, &out[i])) {
                filled++;
            }
        }
    } else {
        cJSON_ArrayForEach(item, root) {
            const int i = item->string ? match_symbol(symbols, n, out, item->string) : -1;
            if (i >= 0 && parse_spark_entry(item, &out[i])) {
                filled++;
            }
        }
    }
    cJSON_Delete(root);
    ESP_LOGI(TAG, "batch: %d/%d symbols", filled, n);
    if (filled == 0) {
        ESP_LOGW(TAG, "batch body (%u B): %.200s", (unsigned)http.length(), http.body());
    }
    return 200;
}

// ---------------------------------------------------------------------------------------------
// Detail history

static const struct {
    const char *range;
    const char *interval;
} kYahooRanges[] = {
    {"1d", "5m"}, {"5d", "30m"}, {"1mo", "60m"}, {"3mo", "1d"},
    {"6mo", "1d"}, {"ytd", "1d"}, {"1y", "1d"}, {"5y", "1wk"},
};

int yahoo_fetch_history(HttpFetcher &http, const char *symbol, DetailRange range, AssetDetail *d)
{
    char encoded[48];
    url_encode_symbol(encoded, sizeof(encoded), symbol);
    const auto &r = kYahooRanges[(int)range];
    char url[200];
    snprintf(url, sizeof(url),
             "https://query1.finance.yahoo.com/v8/finance/chart/%s?range=%s&interval=%s", encoded,
             r.range, r.interval);
    const int status = http.get(url);
    if (status != 200) {
        ESP_LOGW(TAG, "%s %s history: HTTP %d", symbol, r.range, status);
        return status;
    }
    cJSON *root = cJSON_Parse(http.body());
    const cJSON *result = cJSON_GetArrayItem(
        cJSON_GetObjectItem(cJSON_GetObjectItem(root, "chart"), "result"), 0);
    const cJSON *meta = cJSON_GetObjectItem(result, "meta");
    const cJSON *times = cJSON_GetObjectItem(result, "timestamp");
    const cJSON *quote = cJSON_GetArrayItem(
        cJSON_GetObjectItem(cJSON_GetObjectItem(result, "indicators"), "quote"), 0);
    const cJSON *closes = cJSON_GetObjectItem(quote, "close");
    const cJSON *opens = cJSON_GetObjectItem(quote, "open");
    if (!meta || !cJSON_IsArray(times) || !cJSON_IsArray(closes)) {
        ESP_LOGW(TAG, "%s %s history: unexpected response", symbol, r.range);
        cJSON_Delete(root);
        return -1;
    }

    copy_string(d->name, sizeof(d->name), meta, "shortName");
    copy_string(d->name, sizeof(d->name), meta, "longName");
    copy_string(d->exchange, sizeof(d->exchange), meta, "exchangeName");
    copy_string(d->exchange, sizeof(d->exchange), meta, "fullExchangeName");
    copy_string(d->currency, sizeof(d->currency), meta, "currency");
    d->price = number_or_nan(meta, "regularMarketPrice");
    d->high = number_or_nan(meta, "regularMarketDayHigh");
    d->low = number_or_nan(meta, "regularMarketDayLow");
    d->volume = number_or_nan(meta, "regularMarketVolume");
    d->high52 = number_or_nan(meta, "fiftyTwoWeekHigh");
    d->low52 = number_or_nan(meta, "fiftyTwoWeekLow");

    const int total = cJSON_GetArraySize(times);
    float *v = (float *)heap_caps_malloc(sizeof(float) * (total + 1), MALLOC_CAP_SPIRAM);
    uint32_t *ts = (uint32_t *)heap_caps_malloc(sizeof(uint32_t) * (total + 1), MALLOC_CAP_SPIRAM);
    int n = 0;
    int last_valid = -1;
    const cJSON *t = times->child;
    const cJSON *c = closes->child;
    for (int i = 0; t && c; i++, t = t->next, c = c->next) {
        if (cJSON_IsNumber(c) && cJSON_IsNumber(t)) {
            v[n] = (float)c->valuedouble;
            ts[n] = (uint32_t)t->valuedouble;
            n++;
            last_valid = i;
        }
    }

    double prev = range == DetailRange::D1 ? number_or_nan(meta, "previousClose") : NAN;
    if (isnan(prev)) {
        prev = number_or_nan(meta, "chartPreviousClose");
    }
    if (isnan(prev) && n > 0) {
        prev = v[0];
    }
    if (isnan(d->price) && n > 0) {
        d->price = v[n - 1];
    }
    d->change_pct = prev > 0 ? (float)((d->price - prev) / prev * 100.0) : 0.0f;

    // Today's open: earliest bar on the same exchange-local day as the last bar.
    d->open = NAN;
    if (last_valid >= 0 && strcmp(r.interval, "1wk") != 0 && cJSON_IsArray(opens)) {
        const int64_t off = (int64_t)number(meta, "gmtoffset");
        const int64_t last_day =
            ((int64_t)cJSON_GetArrayItem(times, last_valid)->valuedouble + off) / 86400;
        for (int i = last_valid; i >= 0; i--) {
            const int64_t day = ((int64_t)cJSON_GetArrayItem(times, i)->valuedouble + off) / 86400;
            if (day != last_day) {
                break;
            }
            const cJSON *o = cJSON_GetArrayItem(opens, i);
            if (cJSON_IsNumber(o)) {
                d->open = o->valuedouble;
            }
        }
    }
    cJSON_Delete(root);

    detail_set_points(d, v, ts, n);
    heap_caps_free(v);
    heap_caps_free(ts);
    ESP_LOGI(TAG, "%s %s: %d points", symbol, r.range, n);
    return n > 1 ? 200 : -1;
}

// ---------------------------------------------------------------------------------------------
// Fundamentals (quoteSummary needs a session cookie plus a matching "crumb" token)

static char s_cookie[256];
static char s_crumb[48];
static int64_t s_crumb_at;

static bool ensure_crumb(bool force)
{
    const int64_t now = esp_timer_get_time() / 1000000;
    if (!force && s_crumb[0] && now - s_crumb_at < 6 * 3600) {
        return true;
    }
    s_crumb[0] = 0;
    {
        HttpFetcher fc(8 * 1024);
        fc.capture_header("Set-Cookie", "A3=");
        const int status = fc.get("https://fc.yahoo.com/");
        const char *cookie = fc.captured();
        if (!cookie[0]) {
            ESP_LOGW(TAG, "no session cookie (HTTP %d)", status);
            return false;
        }
        const char *semi = strchr(cookie, ';');
        const size_t len = semi ? (size_t)(semi - cookie) : strlen(cookie);
        if (len >= sizeof(s_cookie)) {
            return false;
        }
        memcpy(s_cookie, cookie, len);
        s_cookie[len] = 0;
    }
    HttpFetcher http(1024);
    http.set_header("Cookie", s_cookie);
    http.set_header("Accept", "*/*");  // the crumb is text/plain; JSON-only Accept gets a 406
    const int status = http.get("https://query1.finance.yahoo.com/v1/test/getcrumb");
    const char *body = http.body();
    if (status != 200 || http.length() < 4 || http.length() >= sizeof(s_crumb) ||
        strpbrk(body, " <{\n")) {
        ESP_LOGW(TAG, "crumb: HTTP %d", status);
        return false;
    }
    strlcpy(s_crumb, body, sizeof(s_crumb));
    s_crumb_at = now;
    ESP_LOGI(TAG, "got crumb");
    return true;
}

int yahoo_fetch_fundamentals(const char *symbol, YahooFundamentals *out)
{
    *out = {};
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!ensure_crumb(attempt > 0)) {
            return -1;
        }
        char sym[48];
        char crumb[96];
        url_encode_symbol(sym, sizeof(sym), symbol);
        url_encode(crumb, sizeof(crumb), s_crumb, "/+=&?%#");
        char url[320];
        snprintf(url, sizeof(url),
                 "https://query1.finance.yahoo.com/v10/finance/quoteSummary/%s"
                 "?modules=summaryDetail,defaultKeyStatistics,price&crumb=%s",
                 sym, crumb);
        HttpFetcher http(48 * 1024);
        http.set_header("Cookie", s_cookie);
        const int status = http.get(url);
        if (status == 401 || status == 403) {
            continue;
        }
        if (status != 200) {
            ESP_LOGW(TAG, "%s fundamentals: HTTP %d", symbol, status);
            return status;
        }
        cJSON *root = cJSON_Parse(http.body());
        const cJSON *res = cJSON_GetArrayItem(
            cJSON_GetObjectItem(cJSON_GetObjectItem(root, "quoteSummary"), "result"), 0);
        const cJSON *sd = cJSON_GetObjectItem(res, "summaryDetail");
        const cJSON *ks = cJSON_GetObjectItem(res, "defaultKeyStatistics");
        const cJSON *pr = cJSON_GetObjectItem(res, "price");
        if (!sd) {
            ESP_LOGW(TAG, "%s fundamentals: unexpected response", symbol);
            cJSON_Delete(root);
            return -1;
        }
        out->open = raw_or_nan(sd, "open");
        out->avg_volume = raw_or_nan(sd, "averageVolume");
        out->market_cap = raw_or_nan(sd, "marketCap");
        out->pe = raw_or_nan(sd, "trailingPE");
        out->beta = raw_or_nan(sd, "beta");
        if (isnan(out->beta)) {
            out->beta = raw_or_nan(ks, "beta");
        }
        out->eps = raw_or_nan(ks, "trailingEps");
        const double y = raw_or_nan(sd, "dividendYield");
        out->yield_pct = isnan(y) ? NAN : y * 100.0;
        copy_string(out->name, sizeof(out->name), pr, "shortName");
        copy_string(out->name, sizeof(out->name), pr, "longName");
        out->ok = true;
        cJSON_Delete(root);
        ESP_LOGI(TAG, "%s fundamentals ok", symbol);
        return 200;
    }
    return 401;
}
