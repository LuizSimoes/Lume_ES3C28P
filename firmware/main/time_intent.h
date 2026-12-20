#pragma once
#include "time_service.h"
#include <stddef.h>
typedef enum {
    LUME_TIMER_NOT_REQUEST, LUME_TIMER_READY, LUME_TIMER_NEED_DURATION,
    LUME_TIMER_CANCEL_REQUEST, LUME_TIMER_STATUS_REQUEST, LUME_TIMER_NO_ACTION
} lume_timer_intent_t;
lume_timer_intent_t lume_timer_parse(const char *text,lume_time_command_t *command);

void lume_timer_message(const lume_time_command_t *command,int remaining,char *out,size_t size);
