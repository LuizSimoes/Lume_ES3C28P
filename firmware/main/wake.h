#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

// Modelo de bancada Olá ESP. A palavra Lume exige um modelo próprio.
esp_err_t lume_wake_init(void);
void lume_wake_clear_input(void);
bool lume_wake_feed(const int16_t *samples,size_t count);
