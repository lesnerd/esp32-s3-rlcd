#pragma once

#include <stdint.h>
#include <time.h>

#define MAX_STOCKS 20
#define MAX_COINS 10
#define SPARK_POINTS 40

struct Quote {
    char symbol[16];
    double price;
    float change_pct;
    bool valid;
    bool stale;
};

struct Coin {
    char id[32];
    char symbol[12];
    double price;
    float change_pct;
    uint8_t spark_n;
    float spark[SPARK_POINTS];
    bool valid;
    bool stale;

    // Market stats for the detail view (NAN when unknown).
    char name[32];
    uint16_t rank;
    double market_cap, volume, high_24h, low_24h, ath, atl, supply;
};

enum class WifiStatus : uint8_t { Off, Connecting, Connected, SetupAp };

struct AppState {
    bool sensor_ok;
    float temp_c;
    float humidity;

    float batt_v;
    uint8_t batt_pct;
    bool on_usb;

    WifiStatus wifi;
    int8_t rssi;
    bool ap_active;
    char ssid[33];
    char ip[16];

    bool time_valid;
    bool rtc_ok;
    uint32_t sd_size_mb;

    uint8_t n_stocks;
    Quote stocks[MAX_STOCKS];
    time_t stocks_updated;
    bool stocks_error;

    uint8_t n_coins;
    Coin coins[MAX_COINS];
    time_t coins_updated;
    bool coins_error;

    bool refreshing;
};

enum : uint32_t {
    CH_SENSORS = 1 << 0,
    CH_POWER = 1 << 1,
    CH_WIFI = 1 << 2,
    CH_STOCKS = 1 << 3,
    CH_COINS = 1 << 4,
    CH_CONFIG = 1 << 5,
    CH_TIME = 1 << 6,
    CH_SYSTEM = 1 << 7,
    CH_ALL = 0xFFFFFFFF,
};

void app_state_init(void);
// Locks the shared state for writing. Must be paired with app_state_unlock().
AppState &app_state_lock(void);
void app_state_unlock(uint32_t changed);
void app_state_mark(uint32_t changed);
// Copies the state and returns (and clears) the accumulated change flags.
uint32_t app_state_snapshot(AppState *out);
// Copies the state without touching the change flags.
void app_state_copy(AppState *out);
