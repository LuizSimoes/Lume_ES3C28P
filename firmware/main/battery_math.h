#pragma once
#include <stdbool.h>

typedef struct {
    unsigned stable_seconds;
    bool previous_high, latched, pending;
} lume_battery_estimate_t;

int lume_battery_percent(int mv);
bool lume_battery_estimate_update(lume_battery_estimate_t *state,int mv,unsigned elapsed_seconds);
