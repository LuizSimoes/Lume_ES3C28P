#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum { LUME_TIME_NONE, LUME_TIMER_SET, LUME_TIMER_CANCEL,
               LUME_ALARM_SET, LUME_ALARM_CANCEL, LUME_TIMER_STATUS } lume_time_action_t;
typedef struct {
    lume_time_action_t action;
    int seconds, hour, minute, day; // day: -1 = próxima ocorrência, 0 = hoje, 1 = amanhã
} lume_time_command_t;
enum { LUME_DUE_NONE=0, LUME_DUE_TIMER=1, LUME_DUE_ALARM=2 };
void lume_time_init(bool from_deep_sleep);
bool lume_time_valid(void);
bool lume_time_clock(char *out,int size);
int lume_time_timer_left(void);
bool lume_time_alarm_info(int *hour,int *minute);
esp_err_t lume_time_apply(const lume_time_command_t *cmd);
int lume_time_tick(void);
void lume_time_sleep_prepare(void);
uint64_t lume_time_sleep_us(void);
