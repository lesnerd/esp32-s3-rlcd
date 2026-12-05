#pragma once

#include <lvgl.h>

// Initialises the ST7305 panel, LVGL, and the LVGL handler task.
void lvgl_port_init(void);
bool lvgl_port_lock(int timeout_ms);
void lvgl_port_unlock(void);
