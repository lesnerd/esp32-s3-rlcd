#pragma once

#include <stdbool.h>

bool shtc3_init(void);
bool shtc3_read(float *temp_c, float *humidity);
