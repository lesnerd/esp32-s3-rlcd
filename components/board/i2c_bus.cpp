#include "i2c_bus.h"

#include <esp_log.h>

#include "board_pins.h"

static i2c_master_bus_handle_t s_bus;

void i2c_bus_init(void)
{
    if (s_bus) {
        return;
    }
    i2c_master_bus_config_t cfg = {};
    cfg.i2c_port = I2C_NUM_0;
    cfg.sda_io_num = BOARD_I2C_SDA;
    cfg.scl_io_num = BOARD_I2C_SCL;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.glitch_ignore_cnt = 7;
    cfg.flags.enable_internal_pullup = true;
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &s_bus));
}

i2c_master_dev_handle_t i2c_bus_add(uint8_t addr, uint32_t speed_hz)
{
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address = addr;
    dev.scl_speed_hz = speed_hz;
    i2c_master_dev_handle_t handle = nullptr;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_bus, &dev, &handle));
    return handle;
}

bool i2c_bus_probe(uint8_t addr)
{
    return i2c_master_probe(s_bus, addr, 50) == ESP_OK;
}
