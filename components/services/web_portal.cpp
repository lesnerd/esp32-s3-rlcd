#include "web_portal.h"

#include <stdlib.h>
#include <string.h>
#include <cJSON.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_timer.h>

#include "app_state.h"
#include "config_store.h"
#include "market.h"
#include "time_sync.h"
#include "wifi_mgr.h"

static const char *TAG = "portal";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

static esp_timer_handle_t s_wifi_timer;

static esp_err_t send_json(httpd_req_t *req, char *json, const char *status = "200 OK")
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    const esp_err_t err = httpd_resp_sendstr(req, json ? json : "{}");
    free(json);
    return err;
}

static esp_err_t send_error(httpd_req_t *req, const char *msg)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", false);
    cJSON_AddStringToObject(o, "error", msg);
    char *s = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    return send_json(req, s, "400 Bad Request");
}

static esp_err_t index_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

static esp_err_t config_get_handler(httpd_req_t *req)
{
    return send_json(req, config_to_json(config_get()));
}

static void wifi_apply_cb(void *)
{
    wifi_mgr_reconfigure();
}

static esp_err_t config_post(httpd_req_t *req)
{
    if (req->content_len <= 0 || req->content_len > 8192) {
        return send_error(req, "body too large");
    }
    char *body = (char *)heap_caps_malloc(req->content_len + 1, MALLOC_CAP_SPIRAM);
    int got = 0;
    while (got < (int)req->content_len) {
        const int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r <= 0) {
            heap_caps_free(body);
            return ESP_FAIL;
        }
        got += r;
    }
    body[got] = 0;

    const AppConfig old_cfg = config_get();
    AppConfig cfg = old_cfg;
    char err[96];
    const bool ok = config_from_json(body, &cfg, err, sizeof(err));
    heap_caps_free(body);
    if (!ok) {
        return send_error(req, err);
    }
    config_set(cfg);
    if (strcmp(cfg.timezone, old_cfg.timezone) != 0) {
        time_sync_apply_tz(cfg.timezone);
    }
    const bool wifi_changed = strcmp(cfg.wifi_ssid, old_cfg.wifi_ssid) != 0 ||
                              strcmp(cfg.wifi_pass, old_cfg.wifi_pass) != 0;
    if (wifi_changed) {
        // Reconnect after the response has been delivered.
        esp_timer_stop(s_wifi_timer);
        esp_timer_start_once(s_wifi_timer, 800 * 1000);
    }
    ESP_LOGI(TAG, "config saved (wifi %s)", wifi_changed ? "changed" : "unchanged");

    cJSON *o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", true);
    cJSON_AddBoolToObject(o, "wifi_changed", wifi_changed);
    char *s = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    return send_json(req, s);
}

static esp_err_t refresh_post(httpd_req_t *req)
{
    market_request_refresh();
    return send_json(req, strdup("{\"ok\":true}"));
}

static esp_err_t scan_get(httpd_req_t *req)
{
    return send_json(req, wifi_mgr_scan_json());
}

static esp_err_t status_get(httpd_req_t *req)
{
    static AppState st;
    app_state_copy(&st);

    cJSON *o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "sensor_ok", st.sensor_ok);
    cJSON_AddNumberToObject(o, "temp_c", st.temp_c);
    cJSON_AddNumberToObject(o, "humidity", st.humidity);
    cJSON_AddNumberToObject(o, "batt_v", st.batt_v);
    cJSON_AddNumberToObject(o, "batt_pct", st.batt_pct);
    cJSON_AddBoolToObject(o, "on_usb", st.on_usb);
    cJSON_AddStringToObject(o, "ssid", st.ssid);
    cJSON_AddStringToObject(o, "ip", st.ip);
    cJSON_AddNumberToObject(o, "rssi", st.rssi);
    cJSON_AddBoolToObject(o, "connected", st.wifi == WifiStatus::Connected);
    cJSON_AddBoolToObject(o, "time_valid", st.time_valid);
    cJSON_AddNumberToObject(o, "time", (double)time(nullptr));
    cJSON_AddNumberToObject(o, "uptime_s", (double)(esp_timer_get_time() / 1000000));
    cJSON_AddNumberToObject(o, "stocks_updated", (double)st.stocks_updated);
    cJSON_AddNumberToObject(o, "coins_updated", (double)st.coins_updated);
    cJSON *stocks = cJSON_AddArrayToObject(o, "stocks");
    for (int i = 0; i < st.n_stocks; i++) {
        cJSON *q = cJSON_CreateObject();
        cJSON_AddStringToObject(q, "symbol", st.stocks[i].symbol);
        if (st.stocks[i].valid) {
            cJSON_AddNumberToObject(q, "price", st.stocks[i].price);
            cJSON_AddNumberToObject(q, "change_pct", st.stocks[i].change_pct);
        }
        cJSON_AddBoolToObject(q, "stale", st.stocks[i].stale);
        cJSON_AddItemToArray(stocks, q);
    }
    cJSON *coins = cJSON_AddArrayToObject(o, "coins");
    for (int i = 0; i < st.n_coins; i++) {
        cJSON *c = cJSON_CreateObject();
        cJSON_AddStringToObject(c, "id", st.coins[i].id);
        cJSON_AddStringToObject(c, "symbol", st.coins[i].symbol);
        if (st.coins[i].valid) {
            cJSON_AddNumberToObject(c, "price", st.coins[i].price);
            cJSON_AddNumberToObject(c, "change_pct", st.coins[i].change_pct);
        }
        cJSON_AddBoolToObject(c, "stale", st.coins[i].stale);
        cJSON_AddItemToArray(coins, c);
    }
    char *s = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    return send_json(req, s);
}

static esp_err_t captive_redirect(httpd_req_t *req, httpd_err_code_t)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    return httpd_resp_send(req, nullptr, 0);
}

void web_portal_start(void)
{
    esp_timer_create_args_t args = {};
    args.callback = wifi_apply_cb;
    args.name = "wifi_apply";
    ESP_ERROR_CHECK(esp_timer_create(&args, &s_wifi_timer));

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.max_uri_handlers = 10;
    cfg.lru_purge_enable = true;
    httpd_handle_t server = nullptr;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed");
        return;
    }
    const httpd_uri_t uris[] = {
        {"/", HTTP_GET, index_get, nullptr},
        {"/api/config", HTTP_GET, config_get_handler, nullptr},
        {"/api/config", HTTP_POST, config_post, nullptr},
        {"/api/refresh", HTTP_POST, refresh_post, nullptr},
        {"/api/scan", HTTP_GET, scan_get, nullptr},
        {"/api/status", HTTP_GET, status_get, nullptr},
    };
    for (const auto &u : uris) {
        httpd_register_uri_handler(server, &u);
    }
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, captive_redirect);
    ESP_LOGI(TAG, "settings page on port 80");
}
