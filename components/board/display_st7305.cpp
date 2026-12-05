#include "display_st7305.h"

#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_log.h>

#include "board_pins.h"

static const char *TAG = "st7305";
static constexpr int kFbLen = BOARD_LCD_WIDTH * BOARD_LCD_HEIGHT / 8;

static esp_lcd_panel_io_handle_t s_io;
static uint8_t *s_fb;

static void cmd(uint8_t c)
{
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(s_io, c, nullptr, 0));
}

template <size_t N>
static void cmd(uint8_t c, const uint8_t (&data)[N])
{
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(s_io, c, data, N));
}

static void reset(void)
{
    gpio_set_level(BOARD_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(BOARD_LCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(BOARD_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
}

void display_init(void)
{
    spi_bus_config_t bus = {};
    bus.mosi_io_num = BOARD_LCD_MOSI;
    bus.sclk_io_num = BOARD_LCD_SCK;
    bus.miso_io_num = -1;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = kFbLen;
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io = {};
    io.dc_gpio_num = BOARD_LCD_DC;
    io.cs_gpio_num = BOARD_LCD_CS;
    io.pclk_hz = 10 * 1000 * 1000;
    io.lcd_cmd_bits = 8;
    io.lcd_param_bits = 8;
    io.spi_mode = 0;
    io.trans_queue_depth = 10;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &io, &s_io));

    gpio_config_t rst = {};
    rst.mode = GPIO_MODE_OUTPUT;
    rst.pin_bit_mask = 1ULL << BOARD_LCD_RST;
    ESP_ERROR_CHECK(gpio_config(&rst));

    s_fb = (uint8_t *)heap_caps_malloc(kFbLen, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    assert(s_fb);
    memset(s_fb, 0xFF, kFbLen);

    reset();

    // Init sequence from the Waveshare ESP32-S3-RLCD-4.2 reference driver.
    cmd(0xD6, {0x17, 0x02});
    cmd(0xD1, {0x01});
    cmd(0xC0, {0x11, 0x04});
    cmd(0xC1, {0x69, 0x69, 0x69, 0x69});
    cmd(0xC2, {0x19, 0x19, 0x19, 0x19});
    cmd(0xC4, {0x4B, 0x4B, 0x4B, 0x4B});
    cmd(0xC5, {0x19, 0x19, 0x19, 0x19});
    cmd(0xD8, {0x80, 0xE9});
    cmd(0xB2, {0x02});
    cmd(0xB3, {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45});
    cmd(0xB4, {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45});
    cmd(0x62, {0x32, 0x03, 0x1F});
    cmd(0xB7, {0x13});
    cmd(0xB0, {0x64});
    cmd(0x11);
    vTaskDelay(pdMS_TO_TICKS(200));
    cmd(0xC9, {0x00});
    cmd(0x36, {0x48});
    cmd(0x3A, {0x11});
    cmd(0xB9, {0x20});
    cmd(0xB8, {0x29});
    cmd(0x21);
    cmd(0x2A, {0x12, 0x2A});
    cmd(0x2B, {0x00, 0xC7});
    cmd(0x35, {0x00});
    cmd(0xD0, {0xFF});
    cmd(0x38);
    cmd(0x29);

    display_flush();
    ESP_LOGI(TAG, "panel ready");
}

uint8_t *display_framebuffer(void)
{
    return s_fb;
}

void display_flush(void)
{
    cmd(0x2A, {0x12, 0x2A});
    cmd(0x2B, {0x00, 0xC7});
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(s_io, 0x2C, s_fb, kFbLen));
}
