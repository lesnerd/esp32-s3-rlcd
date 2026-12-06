#include "format.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void fmt_price(char *out, size_t n, double v)
{
    const double a = fabs(v);
    int decimals = 2;
    if (a >= 10000) {
        decimals = 0;
    } else if (a >= 1000) {
        decimals = 1;
    } else if (a < 1) {
        decimals = 4;
    }
    char raw[32];
    snprintf(raw, sizeof(raw), "%.*f", decimals, a);
    char *dot = strchr(raw, '.');
    const int int_len = dot ? (int)(dot - raw) : (int)strlen(raw);

    size_t o = 0;
    if (v < 0 && o + 1 < n) {
        out[o++] = '-';
    }
    for (int i = 0; raw[i] && o + 1 < n; i++) {
        if (i < int_len && i > 0 && (int_len - i) % 3 == 0 && o + 2 < n) {
            out[o++] = ',';
        }
        out[o++] = raw[i];
    }
    out[o] = 0;
}

void fmt_change(char *out, size_t n, float pct)
{
    const float a = fabsf(pct);
    snprintf(out, n, a >= 100 ? "%+.0f%%" : "%+.2f%%", pct);
}

void fmt_compact(char *out, size_t n, double v)
{
    if (isnan(v) || v <= 0) {
        snprintf(out, n, "-");
    } else if (v >= 1e12) {
        snprintf(out, n, "%.2fT", v / 1e12);
    } else if (v >= 1e9) {
        snprintf(out, n, "%.2fB", v / 1e9);
    } else if (v >= 1e6) {
        snprintf(out, n, "%.2fM", v / 1e6);
    } else if (v >= 1e3) {
        snprintf(out, n, "%.1fK", v / 1e3);
    } else {
        snprintf(out, n, "%.0f", v);
    }
}

void fmt_temp(char *out, size_t n, float temp_c, bool fahrenheit)
{
    if (fahrenheit) {
        snprintf(out, n, "%.1f\xC2\xB0" "F", temp_c * 9.0f / 5.0f + 32.0f);
    } else {
        snprintf(out, n, "%.1f\xC2\xB0" "C", temp_c);
    }
}

void fmt_clock(char *out, size_t n, time_t t, bool clock_12h)
{
    if (t < 1700000000) {
        snprintf(out, n, "--:--");
        return;
    }
    struct tm lt;
    localtime_r(&t, &lt);
    if (clock_12h) {
        const int h = lt.tm_hour % 12 == 0 ? 12 : lt.tm_hour % 12;
        snprintf(out, n, "%d:%02d %s", h, lt.tm_min, lt.tm_hour < 12 ? "AM" : "PM");
    } else {
        snprintf(out, n, "%02d:%02d", lt.tm_hour, lt.tm_min);
    }
}
