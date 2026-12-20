#pragma once
#include <stdint.h>
#include <stddef.h>
typedef struct { uint32_t frame, phase; } lume_alert_t;
size_t lume_alert_render(lume_alert_t *state,int16_t *stereo,size_t capacity);
