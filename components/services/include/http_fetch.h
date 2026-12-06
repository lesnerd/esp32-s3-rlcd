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

    // Adds a request header sent with every get() (up to two).
    void set_header(const char *key, const char *value);
    // Remembers the first response header named `name` whose value starts with `prefix`.
    void capture_header(const char *name, const char *prefix);
    const char *captured() const { return captured_; }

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

    struct Header {
        char key[24];
        char value[400];
    };
    Header headers_[2] = {};
    int n_headers_ = 0;

    char capture_name_[24] = {};
    char capture_prefix_[16] = {};
    char captured_[400] = {};
};
