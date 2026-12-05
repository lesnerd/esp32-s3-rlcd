#pragma once

#include <stdint.h>
#include <stddef.h>
#include <driver/i2c_master.h>

void i2c_bus_init(void);
i2c_master_dev_handle_t i2c_bus_add(uint8_t addr, uint32_t speed_hz);
bool i2c_bus_probe(uint8_t addr);
