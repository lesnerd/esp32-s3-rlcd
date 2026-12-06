idf_component_register(
    SRCS
        "lvgl_port.cpp"
        "theme.cpp"
        "format.cpp"
        "status_bar.cpp"
        "page_manager.cpp"
        "detail_view.cpp"
        "pages_registry.cpp"
        "ui.cpp"
        "pages/page_common.cpp"
        "pages/ticker_row.cpp"
        "pages/stocks_page.cpp"
        "pages/crypto_page.cpp"
        "pages/system_page.cpp"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "." "pages"
    REQUIRES services board
    PRIV_REQUIRES esp_timer
)
