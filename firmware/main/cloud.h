#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "time_service.h"

typedef enum {
    LUME_CLOUD_OK, LUME_CLOUD_CONFIG, LUME_CLOUD_WIFI, LUME_CLOUD_CLOCK,
    LUME_CLOUD_AUTH, LUME_CLOUD_QUOTA, LUME_CLOUD_HTTP, LUME_CLOUD_FORMAT,
    LUME_CLOUD_MEMORY, LUME_CLOUD_CANCEL
} lume_cloud_error_t;
typedef struct {
    lume_cloud_error_t error, voice_error;
    char question[384], answer[512];
    lume_time_command_t command;
    bool timer_feedback;
    uint8_t *wav;
    size_t wav_len;
} lume_cloud_result_t;
esp_err_t lume_cloud_init(void);
bool lume_cloud_configured(void);
// Em caso de sucesso, o trabalhador assume a propriedade de wav.
esp_err_t lume_cloud_start(uint8_t *wav,size_t length);
bool lume_cloud_poll(lume_cloud_result_t *result);
void lume_cloud_cancel(void);
void lume_cloud_reset_history(void);
const char *lume_cloud_message(lume_cloud_error_t error);

void lume_cloud_network_start(void);

// O temporizador é aplicado pela tarefa principal antes da confirmação falada.
bool lume_cloud_timer_take(lume_time_command_t *command);
void lume_cloud_timer_ack(bool ok,int remaining);
