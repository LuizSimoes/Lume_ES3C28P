#pragma once
#include "esp_err.h"
#include <stdbool.h>

esp_err_t lume_battery_init(void);
int lume_battery_read_mv(void);
int lume_battery_percent(int mv);
bool lume_battery_update(int mv, unsigned elapsed_seconds);
bool lume_battery_pending(void);
void lume_battery_ack(void);

typedef enum { LUME_CHARGE_UNKNOWN, LUME_CHARGE_OFF, LUME_CHARGE_ACTIVE,
               LUME_USB_PRESENT } lume_charge_state_t;
lume_charge_state_t lume_battery_charge_state(void);
