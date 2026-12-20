#pragma once
#include <stdint.h>
typedef struct { int unused; } model_iface_data_t;
enum { DET_MODE_90=0, DET_MODE_95=1, WAKENET_DETECTED=1 };
typedef struct {
    model_iface_data_t *(*create)(const void *,int);
    int (*get_samp_chunksize)(model_iface_data_t *);
    int (*get_samp_rate)(model_iface_data_t *);
    int (*get_channel_num)(model_iface_data_t *);
    float (*get_det_threshold)(model_iface_data_t *,int);
    int (*detect)(model_iface_data_t *,int16_t *);
    void (*clean)(model_iface_data_t *);
    void (*destroy)(model_iface_data_t *);
} esp_wn_iface_t;
const esp_wn_iface_t *esp_wn_handle_from_name(const char *);
