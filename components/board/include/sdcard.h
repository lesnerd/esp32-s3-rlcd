#pragma once

#include <stdbool.h>
#include <stdint.h>

// Tries to mount the microSD card at /sdcard. Blocks for up to a few seconds when no card is present.
bool sdcard_mount(void);
// Card capacity in MB, or 0 when no card is mounted.
uint32_t sdcard_size_mb(void);
