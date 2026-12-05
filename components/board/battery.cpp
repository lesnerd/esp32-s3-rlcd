#include "battery.h"

#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_log.h>

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static float s_filtered;

// The battery sense line on ADC1 channel 3 (GPIO4) goes through a 1/3 divider.
static constexpr adc_channel_t kChannel = ADC_CHANNEL_3;
static constexpr float kDivider = 3.0f;

void battery_init(void)
{
    adc_oneshot_unit_init_cfg_t unit = {};
    unit.unit_id = ADC_UNIT_1;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &s_adc));

    adc_oneshot_chan_cfg_t chan = {};
    chan.atten = ADC_ATTEN_DB_12;
    chan.bitwidth = ADC_BITWIDTH_12;
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, kChannel, &chan));

    adc_cali_curve_fitting_config_t cali = {};
    cali.unit_id = ADC_UNIT_1;
    cali.chan = kChannel;
    cali.atten = ADC_ATTEN_DB_12;
    cali.bitwidth = ADC_BITWIDTH_12;
    ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&cali, &s_cali));
}

float battery_read_voltage(void)
{
    if (!s_adc) {
        return 0;
    }
    int sum_mv = 0;
    int n = 0;
    for (int i = 0; i < 8; i++) {
        int raw = 0;
        int mv = 0;
        if (adc_oneshot_read(s_adc, kChannel, &raw) == ESP_OK &&
            adc_cali_raw_to_voltage(s_cali, raw, &mv) == ESP_OK) {
            sum_mv += mv;
            n++;
        }
    }
    if (n == 0) {
        return s_filtered;
    }
    const float v = sum_mv / (float)n / 1000.0f * kDivider;
    s_filtered = (s_filtered == 0) ? v : s_filtered * 0.8f + v * 0.2f;
    return s_filtered;
}

uint8_t battery_percent(float volts)
{
    // Piecewise Li-ion discharge curve (resting voltage to percent).
    static const float kCurve[][2] = {
        {3.00f, 0},  {3.45f, 5},  {3.60f, 15}, {3.70f, 30}, {3.77f, 45},
        {3.85f, 60}, {3.95f, 75}, {4.05f, 90}, {4.12f, 100},
    };
    constexpr int n = sizeof(kCurve) / sizeof(kCurve[0]);
    if (volts <= kCurve[0][0]) {
        return 0;
    }
    for (int i = 1; i < n; i++) {
        if (volts < kCurve[i][0]) {
            const float t = (volts - kCurve[i - 1][0]) / (kCurve[i][0] - kCurve[i - 1][0]);
            return (uint8_t)(kCurve[i - 1][1] + t * (kCurve[i][1] - kCurve[i - 1][1]));
        }
    }
    return 100;
}
