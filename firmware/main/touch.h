#pragma once
#include <stdbool.h>
#include "esp_err.h"
typedef struct { int x,y; } lume_point_t;
esp_err_t lume_touch_init(void);
esp_err_t lume_touch_read(bool *pressed,lume_point_t *raw);
lume_point_t lume_touch_map(lume_point_t raw,int mapping);
int lume_touch_fit(const lume_point_t raw[3],const lume_point_t target[3]);
