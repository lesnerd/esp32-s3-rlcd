#pragma once

#include <stddef.h>
#include <esp_http_client.h>

// Reusable HTTPS GET client that accumulates the body into a PSRAM buffer.
class HttpFetcher {
public:
    explicit HttpFetcher(size_t capacity);
    ~HttpFetcher();
    HttpFetcher(const HttpFetcher &) = delete;
    HttpFetcher &operator=(const HttpFetcher &) = delete;

    // Returns the HTTP status (or -1 on transport error). Body is NUL-terminated in body().
    int get(const char *url);
    const char *body() const { return buf_; }
    size_t length() const { return len_; }

private:
    static esp_err_t on_event(esp_http_client_event_t *evt);

    esp_http_client_handle_t client_ = nullptr;
    char *buf_;
    size_t cap_;
    size_t len_ = 0;
    bool overflow_ = false;
};
