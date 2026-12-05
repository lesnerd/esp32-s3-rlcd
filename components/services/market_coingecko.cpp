#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <cJSON.h>
#include <esp_log.h>

#include "market.h"

static const char *TAG = "coingecko";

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
