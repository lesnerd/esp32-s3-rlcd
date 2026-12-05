#pragma once

#include <driver/gpio.h>

#define BOARD_LCD_WIDTH   400
#define BOARD_LCD_HEIGHT  300

#define BOARD_LCD_MOSI    GPIO_NUM_12
#define BOARD_LCD_SCK     GPIO_NUM_11
#define BOARD_LCD_DC      GPIO_NUM_5
#define BOARD_LCD_CS      GPIO_NUM_40
#define BOARD_LCD_RST     GPIO_NUM_41

#define BOARD_I2C_SDA     GPIO_NUM_13
#define BOARD_I2C_SCL     GPIO_NUM_14

#define BOARD_SHTC3_ADDR  0x70
#define BOARD_RTC_ADDR    0x51

#define BOARD_BTN_BOOT    GPIO_NUM_0
#define BOARD_BTN_KEY     GPIO_NUM_18

#define BOARD_SD_CLK      GPIO_NUM_38
#define BOARD_SD_CMD      GPIO_NUM_21
#define BOARD_SD_D0       GPIO_NUM_39
