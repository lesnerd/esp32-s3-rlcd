#include "wifi_mgr.h"

#include <string.h>
#include <cJSON.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <mdns.h>

#include "app_state.h"
#include "config_store.h"
#include "time_sync.h"

static const char *TAG = "wifi";

static constexpr int kFallbackApMs = 20000;
static constexpr int kApLingerMs = 120000;

static esp_timer_handle_t s_retry_timer;
static esp_timer_handle_t s_fallback_timer;
static esp_timer_handle_t s_ap_stop_timer;
static volatile bool s_connected;
static bool s_ap_on;
static bool s_dns_started;
static int s_retries;

static void dns_task(void *)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(53);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (sock < 0 || bind(sock, (sockaddr *)&addr, sizeof(addr)) != 0) {
        ESP_LOGE(TAG, "captive DNS bind failed");
        vTaskDelete(nullptr);
        return;
    }
    uint8_t buf[512];
    for (;;) {
        sockaddr_in from = {};
        socklen_t from_len = sizeof(from);
        const int n = recvfrom(sock, buf, sizeof(buf) - 16, 0, (sockaddr *)&from, &from_len);
        if (n < 12 || !s_ap_on) {
            continue;
        }
        const uint16_t qdcount = (buf[4] << 8) | buf[5];
        if ((buf[2] & 0x80) || qdcount == 0) {
            continue;
        }
        // Walk the first question to find its end.
        int p = 12;
        while (p < n && buf[p] != 0) {
            p += buf[p] + 1;
        }
        p += 5;  // terminator + qtype + qclass
        if (p > n) {
            continue;
        }
        buf[2] = 0x81;  // response, recursion desired
        buf[3] = 0x80;  // recursion available, no error
        buf[4] = 0; buf[5] = 1;   // one question
        buf[6] = 0; buf[7] = 1;   // one answer
        buf[8] = buf[9] = buf[10] = buf[11] = 0;
        const uint8_t answer[] = {0xC0, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x3C,
                                  0x00, 0x04, 192, 168, 4, 1};
        memcpy(buf + p, answer, sizeof(answer));
        sendto(sock, buf, p + sizeof(answer), 0, (sockaddr *)&from, from_len);
    }
}

static void set_ap(bool on)
{
    if (on == s_ap_on) {
        return;
    }
    s_ap_on = on;
    esp_wifi_set_mode(on ? WIFI_MODE_APSTA : WIFI_MODE_STA);
    if (on) {
        wifi_config_t ap = {};
        strlcpy((char *)ap.ap.ssid, WIFI_SETUP_AP_SSID, sizeof(ap.ap.ssid));
        ap.ap.ssid_len = strlen(WIFI_SETUP_AP_SSID);
        ap.ap.channel = 1;
        ap.ap.max_connection = 4;
        ap.ap.authmode = WIFI_AUTH_OPEN;
        esp_wifi_set_config(WIFI_IF_AP, &ap);
        if (!s_dns_started) {
            s_dns_started = true;
            xTaskCreate(dns_task, "captive_dns", 3072, nullptr, 3, nullptr);
        }
        ESP_LOGI(TAG, "setup access point '%s' started", WIFI_SETUP_AP_SSID);
    } else {
        ESP_LOGI(TAG, "setup access point stopped");
    }
    AppState &st = app_state_lock();
    st.ap_active = on;
    if (on && !s_connected) {
        st.wifi = WifiStatus::SetupAp;
    }
    app_state_unlock(CH_WIFI);
}

static void connect_sta(void)
{
    const AppConfig cfg = config_get();
    AppState &st = app_state_lock();
    strlcpy(st.ssid, cfg.wifi_ssid, sizeof(st.ssid));
    st.ip[0] = 0;
    st.wifi = cfg.wifi_ssid[0] ? WifiStatus::Connecting : WifiStatus::SetupAp;
    app_state_unlock(CH_WIFI);

    if (!cfg.wifi_ssid[0]) {
        set_ap(true);
        return;
    }
    wifi_config_t sta = {};
    strlcpy((char *)sta.sta.ssid, cfg.wifi_ssid, sizeof(sta.sta.ssid));
    strlcpy((char *)sta.sta.password, cfg.wifi_pass, sizeof(sta.sta.password));
    sta.sta.threshold.authmode = cfg.wifi_pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    sta.sta.pmf_cfg.capable = true;
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    s_retries = 0;
    esp_wifi_connect();
    esp_timer_stop(s_fallback_timer);
    esp_timer_start_once(s_fallback_timer, (uint64_t)kFallbackApMs * 1000);
}

static void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const bool was_connected = s_connected;
        s_connected = false;
        AppState &st = app_state_lock();
        st.wifi = s_ap_on ? WifiStatus::SetupAp : WifiStatus::Connecting;
        st.ip[0] = 0;
        st.rssi = 0;
        app_state_unlock(CH_WIFI);
        if (was_connected) {
            esp_timer_stop(s_fallback_timer);
            esp_timer_start_once(s_fallback_timer, (uint64_t)kFallbackApMs * 1000);
        }
        const int delay_s = s_retries < 5 ? 2 : (s_retries < 10 ? 10 : 30);
        s_retries++;
        if (config_get().wifi_ssid[0]) {
            esp_timer_stop(s_retry_timer);
            esp_timer_start_once(s_retry_timer, (uint64_t)delay_s * 1000000);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        // This runs on the small sys_evt task, so only record the IP here.
        // RSSI polling and SNTP start happen from wifi_mgr_poll().
        const auto *ev = (ip_event_got_ip_t *)data;
        s_connected = true;
        s_retries = 0;
        esp_timer_stop(s_fallback_timer);
        AppState &st = app_state_lock();
        st.wifi = WifiStatus::Connected;
        snprintf(st.ip, sizeof(st.ip), IPSTR, IP2STR(&ev->ip_info.ip));
        app_state_unlock(CH_WIFI);
        ESP_LOGI(TAG, "connected, ip " IPSTR, IP2STR(&ev->ip_info.ip));
        if (s_ap_on) {
            esp_timer_stop(s_ap_stop_timer);
            esp_timer_start_once(s_ap_stop_timer, (uint64_t)kApLingerMs * 1000);
        }
    }
}

static void retry_cb(void *)
{
    if (!s_connected) {
        esp_wifi_connect();
    }
}

static void fallback_cb(void *)
{
    if (!s_connected) {
        ESP_LOGW(TAG, "no connection after %d s, enabling setup access point", kFallbackApMs / 1000);
        set_ap(true);
    }
}

static void ap_stop_cb(void *)
{
    if (s_connected) {
        set_ap(false);
    }
}

static esp_timer_handle_t make_timer(esp_timer_cb_t cb, const char *name)
{
    esp_timer_create_args_t args = {};
    args.callback = cb;
    args.name = name;
    esp_timer_handle_t t;
    ESP_ERROR_CHECK(esp_timer_create(&args, &t));
    return t;
}

void wifi_mgr_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr));

    s_retry_timer = make_timer(retry_cb, "wifi_retry");
    s_fallback_timer = make_timer(fallback_cb, "wifi_fallback");
    s_ap_stop_timer = make_timer(ap_stop_cb, "wifi_ap_stop");

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    if (mdns_init() == ESP_OK) {
        mdns_hostname_set(WIFI_MDNS_HOSTNAME);
        mdns_instance_name_set("RLCD Dashboard");
        mdns_service_add(nullptr, "_http", "_tcp", 80, nullptr, 0);
    }

    connect_sta();
}

void wifi_mgr_reconfigure(void)
{
    s_connected = false;
    esp_timer_stop(s_retry_timer);
    esp_wifi_disconnect();
    connect_sta();
}

void wifi_mgr_poll(void)
{
    if (!s_connected) {
        return;
    }
    time_sync_start();
    wifi_ap_record_t ap = {};
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        AppState &st = app_state_lock();
        const bool changed = st.rssi != ap.rssi;
        st.rssi = ap.rssi;
        app_state_unlock(changed ? (uint32_t)CH_WIFI : 0u);
    }
}

bool wifi_mgr_connected(void)
{
    return s_connected;
}

char *wifi_mgr_scan_json(void)
{
    cJSON *arr = cJSON_CreateArray();
    wifi_scan_config_t scan = {};
    if (esp_wifi_scan_start(&scan, true) == ESP_OK) {
        uint16_t n = 20;
        wifi_ap_record_t recs[20];
        if (esp_wifi_scan_get_ap_records(&n, recs) == ESP_OK) {
            for (int i = 0; i < n; i++) {
                if (!recs[i].ssid[0]) {
                    continue;
                }
                cJSON *o = cJSON_CreateObject();
                cJSON_AddStringToObject(o, "ssid", (const char *)recs[i].ssid);
                cJSON_AddNumberToObject(o, "rssi", recs[i].rssi);
                cJSON_AddBoolToObject(o, "secure", recs[i].authmode != WIFI_AUTH_OPEN);
                cJSON_AddItemToArray(arr, o);
            }
        }
    }
    char *out = cJSON_PrintUnformatted(arr);
    cJSON_Delete(arr);
    return out;
}
