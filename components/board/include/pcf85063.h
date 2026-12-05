#pragma once

#include <stdbool.h>
#include <time.h>

bool pcf85063_init(void);
// Reads the RTC as UTC. Returns false if the clock is not running or has lost power.
bool pcf85063_read(struct tm *utc);
bool pcf85063_write(const struct tm *utc);
