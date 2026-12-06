idf_component_register(
    SRCS
        "app_state.cpp"
        "config_store.cpp"
        "wifi_mgr.cpp"
        "time_sync.cpp"
        "sensor_task.cpp"
        "http_fetch.cpp"
        "detail_store.cpp"
        "market.cpp"
        "market_yahoo.cpp"
        "market_coingecko.cpp"
        "web_portal.cpp"
    INCLUDE_DIRS "include"
    REQUIRES board esp_http_client
    PRIV_REQUIRES nvs_flash esp_wifi esp_netif esp_event esp_timer esp_http_server json mbedtls lwip
    EMBED_TXTFILES "web/index.html"
)
