#pragma once
#include <stdbool.h>
#include "esp_err.h"

esp_err_t lume_playback_worker_init(void);
esp_err_t lume_playback_worker_start(bool melody);
bool lume_playback_worker_poll(esp_err_t *result);
void lume_playback_worker_stop(void);
esp_err_t lume_playback_worker_start_alert(void);
