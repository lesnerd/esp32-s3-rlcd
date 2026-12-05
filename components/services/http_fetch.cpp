#include "http_fetch.h"

#include <string.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_log.h>

static const char *TAG = "http";
static const char *kUserAgent =
    "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/124.0 Safari/537.36";

HttpFetcher::HttpFetcher(size_t capacity) : cap_(capacity)
{
    buf_ = (char *)heap_caps_malloc(cap_, MALLOC_CAP_SPIRAM);
    assert(buf_);
    buf_[0] = 0;
}

HttpFetcher::~HttpFetcher()
{
    if (client_) {
        esp_http_client_cleanup(client_);
    }
    heap_caps_free(buf_);
}

esp_err_t HttpFetcher::on_event(esp_http_client_event_t *evt)
{
    auto *self = (HttpFetcher *)evt->user_data;
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data_len > 0) {
        if (self->len_ + evt->data_len >= self->cap_) {
            self->overflow_ = true;
            return ESP_OK;
        }
        memcpy(self->buf_ + self->len_, evt->data, evt->data_len);
        self->len_ += evt->data_len;
    }
    return ESP_OK;
}

int HttpFetcher::get(const char *url)
{
    len_ = 0;
    overflow_ = false;
    buf_[0] = 0;
    if (!client_) {
        esp_http_client_config_t cfg = {};
        cfg.url = url;
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
        cfg.timeout_ms = 12000;
        cfg.user_agent = kUserAgent;
        cfg.buffer_size = 4096;
        cfg.buffer_size_tx = 2048;
        cfg.keep_alive_enable = true;
        cfg.event_handler = on_event;
        cfg.user_data = this;
        client_ = esp_http_client_init(&cfg);
        if (!client_) {
            return -1;
        }
        esp_http_client_set_header(client_, "Accept", "application/json");
    } else {
        esp_http_client_set_url(client_, url);
    }
    const esp_err_t err = esp_http_client_perform(client_);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "GET %s failed: %s", url, esp_err_to_name(err));
        esp_http_client_cleanup(client_);
        client_ = nullptr;
        return -1;
    }
    buf_[len_] = 0;
    const int status = esp_http_client_get_status_code(client_);
    if (overflow_) {
        ESP_LOGW(TAG, "response truncated (%u bytes buffer)", (unsigned)cap_);
        return -1;
    }
    return status;
}
