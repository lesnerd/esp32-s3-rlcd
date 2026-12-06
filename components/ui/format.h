#pragma once

#include <stddef.h>
#include <time.h>

// Price with precision scaled to magnitude and thousands separators (e.g. 97,123 / 231.40 / 0.1234).
void fmt_price(char *out, size_t n, double v);
void fmt_change(char *out, size_t n, float pct);
void fmt_temp(char *out, size_t n, float temp_c, bool fahrenheit);
// Large quantities as "14.97B" / "1.35M" / "992.1K"; "-" when NAN or not positive.
void fmt_compact(char *out, size_t n, double v);
// "HH:MM" (or "h:MM AM") in local time, or "--:--" if the clock was never set.
void fmt_clock(char *out, size_t n, time_t t, bool clock_12h);
