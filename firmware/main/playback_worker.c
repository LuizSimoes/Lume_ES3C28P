#include "playback_worker.h"
#include "audio.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

// O trabalhador alimenta o I2S independentemente das atualizações da tela.
static SemaphoreHandle_t start_sem, stop_sem, done_sem;
static bool active;
static enum { PLAY_WAV, PLAY_MELODY, PLAY_ALERT } mode;
static esp_err_t result;

static void worker(void *unused)
{
    (void)unused;
    for (;;) {
        xSemaphoreTake(start_sem,portMAX_DELAY);
        bool finished=false;
        esp_err_t e=ESP_OK;
        while (!finished && xSemaphoreTake(stop_sem,0)!=pdTRUE) {
            if (mode==PLAY_ALERT) e=lume_audio_alert_step(&finished);
            else if (mode==PLAY_MELODY) e=lume_audio_melody_step(&finished);
            else e=lume_audio_play_step(&finished);
            if (e!=ESP_OK) break;
        }
        result=e;
        xSemaphoreGive(done_sem);
    }
}

esp_err_t lume_playback_worker_init(void)
{
    if (start_sem) return ESP_ERR_INVALID_STATE;
    start_sem=xSemaphoreCreateBinary();
    stop_sem=xSemaphoreCreateBinary();
    done_sem=xSemaphoreCreateBinary();
    if (!start_sem || !stop_sem || !done_sem) goto fail;
#if CONFIG_FREERTOS_UNICORE
    const BaseType_t core=0;
#else
    const BaseType_t core=1;
#endif
    if (xTaskCreatePinnedToCore(worker,"lume_play",6144,NULL,12,NULL,core)!=pdPASS) goto fail;
    return ESP_OK;
fail:
    if (start_sem) vSemaphoreDelete(start_sem);
    if (stop_sem) vSemaphoreDelete(stop_sem);
    if (done_sem) vSemaphoreDelete(done_sem);
    start_sem=stop_sem=done_sem=NULL;
    return ESP_ERR_NO_MEM;
}

esp_err_t lume_playback_worker_start(bool melody)
{
    if (!start_sem || active) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(stop_sem,0);
    mode=melody?PLAY_MELODY:PLAY_WAV; active=true;
    if (xSemaphoreGive(start_sem)!=pdTRUE) { active=false; return ESP_FAIL; }
    return ESP_OK;
}

esp_err_t lume_playback_worker_start_alert(void)
{
    if (!start_sem || active) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(stop_sem,0);
    mode=PLAY_ALERT; active=true;
    if (xSemaphoreGive(start_sem)!=pdTRUE) { active=false; return ESP_FAIL; }
    return ESP_OK;
}
bool lume_playback_worker_poll(esp_err_t *out)
{
    if (!active || !out || xSemaphoreTake(done_sem,0)!=pdTRUE) return false;
    *out=result; active=false;
    return true;
}

void lume_playback_worker_stop(void)
{
    if (!active) return;
    xSemaphoreGive(stop_sem);
    xSemaphoreTake(done_sem,portMAX_DELAY);
    active=false;
}
