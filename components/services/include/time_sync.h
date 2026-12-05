#pragma once

// Applies the timezone and seeds system time from the RTC (if it holds a valid time).
void time_sync_init(void);
// Starts SNTP once a network is up. Safe to call more than once.
void time_sync_start(void);
void time_sync_apply_tz(const char *posix_tz);
