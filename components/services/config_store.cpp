#include "config_store.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cJSON.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <nvs.h>
#include <nvs_flash.h>

static const char *TAG = "config";
static const char *kNvsNs = "dash";
static const char *kNvsKey = "config";
static const char *kNvsWifiPass = "wifi_pass";

static AppConfig s_cfg;
static uint32_t s_version = 1;
static SemaphoreHandle_t s_mutex;

static const char *const *s_page_ids;
static const char *const *s_page_titles;
static size_t s_n_page_ids;

static const char *kDefaultStocks[] = {
    "AAPL", "MSFT", "NVDA", "GOOGL", "AMZN", "META", "TSLA", "AVGO", "BRK-B", "JPM",
    "V", "LLY", "UNH", "XOM", "MA", "COST", "NFLX", "AMD", "ORCL", "SPY",
};
static const char *kDefaultCoins[] = {
    "bitcoin", "ethereum", "solana", "binancecoin", "ripple",
    "cardano", "dogecoin", "avalanche-2", "chainlink", "polkadot",
};
static const char *kDefaultPages[] = {"stocks", "crypto", "system"};

template <size_t N>
static void copy_str(char (&dst)[N], const char *src)
{
    strlcpy(dst, src ? src : "", N);
}

static void set_defaults(AppConfig *c)
{
    memset(c, 0, sizeof(*c));
    copy_str(c->timezone, "EET-2EEST,M3.5.0/3,M10.5.0/4");
    c->n_stocks = sizeof(kDefaultStocks) / sizeof(kDefaultStocks[0]);
    for (int i = 0; i < c->n_stocks; i++) {
        copy_str(c->stocks[i], kDefaultStocks[i]);
    }
    c->n_coins = sizeof(kDefaultCoins) / sizeof(kDefaultCoins[0]);
    for (int i = 0; i < c->n_coins; i++) {
        copy_str(c->coins[i], kDefaultCoins[i]);
    }
    copy_str(c->currency, "usd");
    c->stock_refresh_s = 60;
    c->crypto_refresh_s = 120;
    c->rotate_s = 0;
    c->n_pages = sizeof(kDefaultPages) / sizeof(kDefaultPages[0]);
    for (int i = 0; i < c->n_pages; i++) {
        copy_str(c->pages[i], kDefaultPages[i]);
    }
}

static bool valid_symbol(const char *s)
{
    const size_t n = strlen(s);
    if (n == 0 || n > 15) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        const char ch = s[i];
        if (!(isupper((unsigned char)ch) || isdigit((unsigned char)ch) || ch == '.' || ch == '-' ||
              ch == '^' || ch == '=')) {
            return false;
        }
    }
    return true;
}

static bool valid_slug(const char *s, size_t max_len)
{
    const size_t n = strlen(s);
    if (n == 0 || n > max_len) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        const char ch = s[i];
        if (!(islower((unsigned char)ch) || isdigit((unsigned char)ch) || ch == '-' || ch == '_')) {
            return false;
        }
    }
    return true;
}

static uint16_t clamp_u16(int v, int lo, int hi)
{
    return (uint16_t)(v < lo ? lo : (v > hi ? hi : v));
}

char *config_to_json(const AppConfig &c)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "wifi_ssid", c.wifi_ssid);
    cJSON_AddBoolToObject(root, "wifi_has_pass", c.wifi_pass[0] != 0);
    cJSON_AddStringToObject(root, "timezone", c.timezone);
    cJSON *stocks = cJSON_AddArrayToObject(root, "stocks");
    for (int i = 0; i < c.n_stocks; i++) {
        cJSON_AddItemToArray(stocks, cJSON_CreateString(c.stocks[i]));
    }
    cJSON *coins = cJSON_AddArrayToObject(root, "coins");
    for (int i = 0; i < c.n_coins; i++) {
        cJSON_AddItemToArray(coins, cJSON_CreateString(c.coins[i]));
    }
    cJSON_AddStringToObject(root, "currency", c.currency);
    cJSON_AddNumberToObject(root, "stock_refresh_s", c.stock_refresh_s);
    cJSON_AddNumberToObject(root, "crypto_refresh_s", c.crypto_refresh_s);
    cJSON_AddNumberToObject(root, "rotate_s", c.rotate_s);
    cJSON_AddBoolToObject(root, "fahrenheit", c.fahrenheit);
    cJSON_AddBoolToObject(root, "clock_12h", c.clock_12h);
    cJSON *pages = cJSON_AddArrayToObject(root, "pages");
    for (int i = 0; i < c.n_pages; i++) {
        cJSON_AddItemToArray(pages, cJSON_CreateString(c.pages[i]));
    }
    cJSON *avail = cJSON_AddArrayToObject(root, "available_pages");
    for (size_t i = 0; i < s_n_page_ids; i++) {
        cJSON *p = cJSON_CreateObject();
        cJSON_AddStringToObject(p, "id", s_page_ids[i]);
        cJSON_AddStringToObject(p, "title", s_page_titles[i]);
        cJSON_AddItemToArray(avail, p);
    }
    cJSON_AddNumberToObject(root, "max_stocks", MAX_STOCKS);
    cJSON_AddNumberToObject(root, "max_coins", MAX_COINS);
    char *out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return out;
}

static bool page_known(const char *id)
{
    if (s_n_page_ids == 0) {
        return true;
    }
    for (size_t i = 0; i < s_n_page_ids; i++) {
        if (strcmp(s_page_ids[i], id) == 0) {
            return true;
        }
    }
    return false;
}

bool config_from_json(const char *json, AppConfig *c, char *err, size_t err_len)
{
    cJSON *root = cJSON_Parse(json);
    if (!cJSON_IsObject(root)) {
        snprintf(err, err_len, "invalid JSON");
        cJSON_Delete(root);
        return false;
    }
    bool ok = true;
    const cJSON *it;

    if ((it = cJSON_GetObjectItem(root, "wifi_ssid")) && cJSON_IsString(it)) {
        copy_str(c->wifi_ssid, it->valuestring);
    }
    // An empty password field means "keep the saved one"; wifi_clear_pass forces an open network.
    if ((it = cJSON_GetObjectItem(root, "wifi_pass")) && cJSON_IsString(it) && it->valuestring[0]) {
        copy_str(c->wifi_pass, it->valuestring);
    }
    if (cJSON_IsTrue(cJSON_GetObjectItem(root, "wifi_clear_pass"))) {
        c->wifi_pass[0] = 0;
    }
    if ((it = cJSON_GetObjectItem(root, "timezone")) && cJSON_IsString(it) && it->valuestring[0]) {
        copy_str(c->timezone, it->valuestring);
    }
    if ((it = cJSON_GetObjectItem(root, "stocks")) && cJSON_IsArray(it)) {
        AppConfig tmp = *c;
        tmp.n_stocks = 0;
        const cJSON *s;
        cJSON_ArrayForEach(s, it) {
            if (!cJSON_IsString(s) || !s->valuestring[0]) {
                continue;
            }
            char sym[16];
            copy_str(sym, s->valuestring);
            for (char *p = sym; *p; p++) {
                *p = (char)toupper((unsigned char)*p);
            }
            if (!valid_symbol(sym)) {
                snprintf(err, err_len, "invalid stock symbol: %s", s->valuestring);
                ok = false;
                break;
            }
            if (tmp.n_stocks >= MAX_STOCKS) {
                snprintf(err, err_len, "at most %d stocks", MAX_STOCKS);
                ok = false;
                break;
            }
            copy_str(tmp.stocks[tmp.n_stocks++], sym);
        }
        if (ok) {
            c->n_stocks = tmp.n_stocks;
            memcpy(c->stocks, tmp.stocks, sizeof(c->stocks));
        }
    }
    if (ok && (it = cJSON_GetObjectItem(root, "coins")) && cJSON_IsArray(it)) {
        AppConfig tmp = *c;
        tmp.n_coins = 0;
        const cJSON *s;
        cJSON_ArrayForEach(s, it) {
            if (!cJSON_IsString(s) || !s->valuestring[0]) {
                continue;
            }
            char id[32];
            copy_str(id, s->valuestring);
            for (char *p = id; *p; p++) {
                *p = (char)tolower((unsigned char)*p);
            }
            if (!valid_slug(id, 31)) {
                snprintf(err, err_len, "invalid coin id: %s", s->valuestring);
                ok = false;
                break;
            }
            if (tmp.n_coins >= MAX_COINS) {
                snprintf(err, err_len, "at most %d coins", MAX_COINS);
                ok = false;
                break;
            }
            copy_str(tmp.coins[tmp.n_coins++], id);
        }
        if (ok) {
            c->n_coins = tmp.n_coins;
            memcpy(c->coins, tmp.coins, sizeof(c->coins));
        }
    }
    if (ok && (it = cJSON_GetObjectItem(root, "currency")) && cJSON_IsString(it)) {
        char cur[8];
        copy_str(cur, it->valuestring);
        for (char *p = cur; *p; p++) {
            *p = (char)tolower((unsigned char)*p);
        }
        if (!valid_slug(cur, 7)) {
            snprintf(err, err_len, "invalid currency");
            ok = false;
        } else {
            copy_str(c->currency, cur);
        }
    }
    if ((it = cJSON_GetObjectItem(root, "stock_refresh_s")) && cJSON_IsNumber(it)) {
        c->stock_refresh_s = clamp_u16(it->valueint, 30, 3600);
    }
    if ((it = cJSON_GetObjectItem(root, "crypto_refresh_s")) && cJSON_IsNumber(it)) {
        c->crypto_refresh_s = clamp_u16(it->valueint, 60, 3600);
    }
    if ((it = cJSON_GetObjectItem(root, "rotate_s")) && cJSON_IsNumber(it)) {
        c->rotate_s = it->valueint <= 0 ? 0 : clamp_u16(it->valueint, 5, 3600);
    }
    if ((it = cJSON_GetObjectItem(root, "fahrenheit")) && cJSON_IsBool(it)) {
        c->fahrenheit = cJSON_IsTrue(it);
    }
    if ((it = cJSON_GetObjectItem(root, "clock_12h")) && cJSON_IsBool(it)) {
        c->clock_12h = cJSON_IsTrue(it);
    }
    if (ok && (it = cJSON_GetObjectItem(root, "pages")) && cJSON_IsArray(it)) {
        AppConfig tmp = *c;
        tmp.n_pages = 0;
        const cJSON *s;
        cJSON_ArrayForEach(s, it) {
            if (cJSON_IsString(s) && valid_slug(s->valuestring, 11) && page_known(s->valuestring) &&
                tmp.n_pages < MAX_PAGES) {
                copy_str(tmp.pages[tmp.n_pages++], s->valuestring);
            }
        }
        if (tmp.n_pages == 0) {
            snprintf(err, err_len, "enable at least one page");
            ok = false;
        } else {
            c->n_pages = tmp.n_pages;
            memcpy(c->pages, tmp.pages, sizeof(c->pages));
        }
    }
    cJSON_Delete(root);
    return ok;
}

static void save_locked(void)
{
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed");
        return;
    }
    char *json = config_to_json(s_cfg);
    nvs_set_str(h, kNvsKey, json);
    nvs_set_str(h, kNvsWifiPass, s_cfg.wifi_pass);
    nvs_commit(h);
    nvs_close(h);
    free(json);
}

void config_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    set_defaults(&s_cfg);
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READONLY, &h) != ESP_OK) {
        ESP_LOGI(TAG, "no saved config, using defaults");
        return;
    }
    size_t len = 0;
    if (nvs_get_str(h, kNvsKey, nullptr, &len) == ESP_OK && len > 0) {
        char *json = (char *)malloc(len);
        if (json && nvs_get_str(h, kNvsKey, json, &len) == ESP_OK) {
            char e[64];
            if (!config_from_json(json, &s_cfg, e, sizeof(e))) {
                ESP_LOGW(TAG, "saved config rejected: %s", e);
            }
        }
        free(json);
    }
    len = sizeof(s_cfg.wifi_pass);
    nvs_get_str(h, kNvsWifiPass, s_cfg.wifi_pass, &len);
    nvs_close(h);
    ESP_LOGI(TAG, "loaded: ssid='%s' stocks=%d coins=%d", s_cfg.wifi_ssid, s_cfg.n_stocks, s_cfg.n_coins);
}

AppConfig config_get(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    AppConfig c = s_cfg;
    xSemaphoreGive(s_mutex);
    return c;
}

void config_set(const AppConfig &cfg)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_cfg = cfg;
    s_version++;
    save_locked();
    xSemaphoreGive(s_mutex);
    app_state_mark(CH_CONFIG);
}

uint32_t config_version(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const uint32_t v = s_version;
    xSemaphoreGive(s_mutex);
    return v;
}

void config_clear_wifi(void)
{
    AppConfig c = config_get();
    c.wifi_ssid[0] = 0;
    c.wifi_pass[0] = 0;
    config_set(c);
}

void config_set_available_pages(const char *const *ids, const char *const *titles, size_t n)
{
    s_page_ids = ids;
    s_page_titles = titles;
    s_n_page_ids = n;
}
