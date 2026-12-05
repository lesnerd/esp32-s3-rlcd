#pragma once

#include <stddef.h>
#include <stdint.h>

#include "app_state.h"

#define MAX_PAGES 8

struct AppConfig {
    char wifi_ssid[33];
    char wifi_pass[65];
    char timezone[64];

    uint8_t n_stocks;
    char stocks[MAX_STOCKS][16];
    uint8_t n_coins;
    char coins[MAX_COINS][32];
    char currency[8];

    uint16_t stock_refresh_s;
    uint16_t crypto_refresh_s;
    uint16_t rotate_s;
    bool fahrenheit;
    bool clock_12h;

    uint8_t n_pages;
    char pages[MAX_PAGES][12];
};

void config_init(void);
AppConfig config_get(void);
// Validates, persists to NVS, bumps the version and marks CH_CONFIG.
void config_set(const AppConfig &cfg);
// Incremented on every successful config_set().
uint32_t config_version(void);
void config_clear_wifi(void);

// Page ids the UI knows about, used for validation and by the settings page.
void config_set_available_pages(const char *const *ids, const char *const *titles, size_t n);

// Serialises the config (the Wi-Fi password is never included). Caller frees with free().
char *config_to_json(const AppConfig &cfg);
// Parses a JSON body on top of `base`. Returns false and fills `err` on validation failure.
bool config_from_json(const char *json, AppConfig *base, char *err, size_t err_len);
