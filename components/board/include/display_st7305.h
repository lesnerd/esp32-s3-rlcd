#pragma once

#include <stdint.h>
#include <stdbool.h>

// 400x300 landscape, 1 bit per pixel ST7305 reflective LCD.
void display_init(void);

// Sets a pixel in the panel frame buffer (white = true). Call display_flush() to send it.
static inline void display_set_pixel(uint8_t *fb, int x, int y, bool white)
{
    const int inv_y = 299 - y;
    const uint32_t index = (uint32_t)(x >> 1) * 75 + (inv_y >> 2);
    const uint8_t mask = 1 << (7 - (((inv_y & 3) << 1) | (x & 1)));
    if (white) {
        fb[index] |= mask;
    } else {
        fb[index] &= ~mask;
    }
}

uint8_t *display_framebuffer(void);
void display_flush(void);
