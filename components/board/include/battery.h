#pragma once

#include <stdint.h>

void battery_init(void);
// Smoothed battery voltage in volts (0 if the ADC is unavailable).
float battery_read_voltage(void);
uint8_t battery_percent(float volts);
