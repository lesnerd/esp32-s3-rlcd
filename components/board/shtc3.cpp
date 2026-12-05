#include "shtc3.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <rom/ets_sys.h>

#include "board_pins.h"
#include "i2c_bus.h"

static const char *TAG = "shtc3";
static i2c_master_dev_handle_t s_dev;

static bool send(uint16_t command)
{
    const uint8_t buf[2] = {(uint8_t)(command >> 8), (uint8_t)command};
    return i2c_master_transmit(s_dev, buf, 2, 50) == ESP_OK;
}

static uint8_t crc8(const uint8_t *data, int len)
{
    uint8_t crc = 0xFF;
    for (int i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

bool shtc3_init(void)
{
    if (!i2c_bus_probe(BOARD_SHTC3_ADDR)) {
        ESP_LOGW(TAG, "not found");
        return false;
    }
    s_dev = i2c_bus_add(BOARD_SHTC3_ADDR, 400000);
    send(0x3517);  // wakeup
    ets_delay_us(300);
    send(0x805D);  // soft reset
    vTaskDelay(pdMS_TO_TICKS(2));
    send(0xB098);  // sleep
    return true;
}

bool shtc3_read(float *temp_c, float *humidity)
{
    if (!s_dev) {
        return false;
    }
    bool ok = false;
    uint8_t rx[6] = {};
    if (send(0x3517)) {
        ets_delay_us(300);
        if (send(0x7866)) {  // measure, temperature first, no clock stretching
            vTaskDelay(pdMS_TO_TICKS(15));
            if (i2c_master_receive(s_dev, rx, 6, 50) == ESP_OK &&
                crc8(rx, 2) == rx[2] && crc8(rx + 3, 2) == rx[5]) {
                const uint16_t t = (rx[0] << 8) | rx[1];
                const uint16_t h = (rx[3] << 8) | rx[4];
                *temp_c = -45.0f + 175.0f * t / 65536.0f;
                *humidity = 100.0f * h / 65536.0f;
                ok = true;
            }
        }
    }
    send(0xB098);
    return ok;
}
