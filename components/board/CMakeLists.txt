idf_component_register(
    SRCS
        "display_st7305.cpp"
        "i2c_bus.cpp"
        "shtc3.cpp"
        "pcf85063.cpp"
        "battery.cpp"
        "buttons.cpp"
        "sdcard.cpp"
    INCLUDE_DIRS "include"
    REQUIRES driver esp_lcd esp_adc
    PRIV_REQUIRES esp_timer fatfs sdmmc
)
