#pragma once

// Builds the screen (status bar + pages) and starts the UI refresh timer.
// Must be called after lvgl_port_init(), config_init() and app_state_init().
void ui_init(void);
