#include "pcf85063.h"

#include <esp_log.h>

#include "board_pins.h"
#include "i2c_bus.h"

static const char *TAG = "pcf85063";
static i2c_master_dev_handle_t s_dev;

static uint8_t bcd2dec(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t dec2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

bool pcf85063_init(void)
{
    if (!i2c_bus_probe(BOARD_RTC_ADDR)) {
        ESP_LOGW(TAG, "not found");
        return false;
    }
    s_dev = i2c_bus_add(BOARD_RTC_ADDR, 400000);
    return true;
}

bool pcf85063_read(struct tm *utc)
{
    if (!s_dev) {
        return false;
    }
    const uint8_t reg = 0x04;
    uint8_t r[7];
    if (i2c_master_transmit_receive(s_dev, &reg, 1, r, 7, 50) != ESP_OK) {
        return false;
    }
    if (r[0] & 0x80) {  // oscillator stopped: time is invalid
        return false;
    }
    *utc = {};
    utc->tm_sec = bcd2dec(r[0] & 0x7F);
    utc->tm_min = bcd2dec(r[1] & 0x7F);
    utc->tm_hour = bcd2dec(r[2] & 0x3F);
    utc->tm_mday = bcd2dec(r[3] & 0x3F);
    utc->tm_wday = r[4] & 0x07;
    utc->tm_mon = bcd2dec(r[5] & 0x1F) - 1;
    utc->tm_year = bcd2dec(r[6]) + 100;
    return utc->tm_year >= 124;
}

bool pcf85063_write(const struct tm *utc)
{
    if (!s_dev) {
        return false;
    }
    const uint8_t buf[8] = {
        0x04,
        dec2bcd(utc->tm_sec),
        dec2bcd(utc->tm_min),
        dec2bcd(utc->tm_hour),
        dec2bcd(utc->tm_mday),
        (uint8_t)utc->tm_wday,
        dec2bcd(utc->tm_mon + 1),
        dec2bcd(utc->tm_year % 100),
    };
    return i2c_master_transmit(s_dev, buf, sizeof(buf), 50) == ESP_OK;
}
