#include "wake.h"
#include <limits.h>
#include <stdlib.h>
#include <math.h>
#include "esp_log.h"
#include "esp_wn_models.h"
#include "model_path.h"

static const char *TAG="lume_wake";
static srmodel_list_t *models;
static const esp_wn_iface_t *iface;
static model_iface_data_t *instance;
static int16_t *buffer;
static size_t chunk_size, used;

// Ganho fixo apenas para o detector. A gravação mantém seu caminho original.
enum { WAKE_GAIN=4, METRICS_SAMPLES=16000 };
static uint64_t input_energy;
static uint32_t input_samples, input_peak, clipped, blocks;
static void clear_metrics(void)
{
    input_energy=0;
    input_samples=input_peak=clipped=blocks=0;
}

esp_err_t lume_wake_init(void)
{
    if (instance) return ESP_OK;
    models=esp_srmodel_init("model");
    if (!models) return ESP_ERR_NOT_FOUND;
    char *name=esp_srmodel_filter(models,"wn10","pt_olaesp");
    if (!name) goto fail;
    iface=esp_wn_handle_from_name(name);
    if (!iface) goto fail;
    instance=iface->create(name,DET_MODE_95);
    if (!instance) goto fail;
    int samples=iface->get_samp_chunksize(instance);
    if (samples<=0 || iface->get_samp_rate(instance)!=16000 ||
        iface->get_channel_num(instance)!=1) goto fail;
    chunk_size=(size_t)samples;
    buffer=calloc(chunk_size,sizeof(*buffer));
    if (!buffer) goto fail;
    ESP_LOGI(TAG,"Modelo %s pronto, %u amostras/bloco, ganho %dx",name,
             (unsigned)chunk_size,WAKE_GAIN);
    if (iface->get_det_threshold)
        ESP_LOGI(TAG,"Modo sensivel 95, limiar=%.3f",(double)iface->get_det_threshold(instance,1));
    return ESP_OK;
fail:
    if (instance && iface) iface->destroy(instance);
    instance=NULL; iface=NULL;
    esp_srmodel_deinit(models); models=NULL;
    return ESP_ERR_INVALID_STATE;
}

void lume_wake_clear_input(void)
{
    used=0;
    clear_metrics();
    if (buffer) for (size_t i=0;i<chunk_size;++i) buffer[i]=0;
    // O clean do WakeNet acessa uma fila MFCC nula no uso direto com PCM.
    // Limpar somente o acumulador local evita o panic observado na M2.1.
}

bool lume_wake_feed(const int16_t *samples,size_t count)
{
    if (!instance || !samples || !buffer) return false;
    for (size_t i=0;i<count;++i) {
        int32_t raw=samples[i];
        uint32_t magnitude=(uint32_t)(raw<0?-raw:raw);
        input_energy+=(uint64_t)((int64_t)raw*raw);
        if (magnitude>input_peak) input_peak=magnitude;
        ++input_samples;
        int32_t v=raw*WAKE_GAIN;
        if (v>INT16_MAX) { v=INT16_MAX; ++clipped; }
        if (v<INT16_MIN) { v=INT16_MIN; ++clipped; }
        buffer[used++]=(int16_t)v;
        if (used==chunk_size) {
            used=0;
            ++blocks;
            if (iface->detect(instance,buffer)==WAKENET_DETECTED) {
                ESP_LOGI(TAG,"Palavra de teste detectada");
                return true;
            }
        }
        if (input_samples>=METRICS_SAMPLES) {
            unsigned rms=(unsigned)sqrt((double)input_energy/input_samples);
            ESP_LOGI(TAG,"Mic bruto rms=%u pico=%u cortes_ganho=%u blocos=%u",
                     rms,(unsigned)input_peak,(unsigned)clipped,(unsigned)blocks);
            clear_metrics();
        }
    }
    return false;
}
