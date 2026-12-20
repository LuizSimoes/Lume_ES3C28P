#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum { LUME_VOLUME_LOW, LUME_VOLUME_MEDIUM, LUME_VOLUME_HIGH, LUME_VOLUME_COUNT } lume_volume_t;
esp_err_t lume_audio_init(void);
esp_err_t lume_audio_volume(int volume);
esp_err_t lume_audio_capture_begin(void);
esp_err_t lume_audio_capture_step(bool *full);
esp_err_t lume_audio_capture_finish(void);
esp_err_t lume_audio_play_begin(void);
esp_err_t lume_audio_play_step(bool *finished);
esp_err_t lume_audio_melody_begin(void);
esp_err_t lume_audio_melody_step(bool *finished);
void lume_audio_abort(void);
esp_err_t lume_audio_notice(void);

// Fluxo local de bancada com pré-captura curta para preservar a primeira sílaba.
typedef struct { int rms, duration_ms; bool full; } lume_audio_frame_t;
esp_err_t lume_audio_stream_begin(void);
esp_err_t lume_audio_stream_step(lume_audio_frame_t *frame);
esp_err_t lume_audio_stream_commit(void);
esp_err_t lume_audio_stream_finish(void);

// Opcionalmente copia o canal esquerdo para o detector de palavra.
enum { LUME_AUDIO_CHUNK=256 };
esp_err_t lume_audio_stream_step_mono(lume_audio_frame_t *frame,int16_t *mono,size_t capacity,size_t *count);
void lume_audio_stream_clear_preroll(void);

uint32_t lume_audio_stream_overflows(void);

// Os buffers retornados pertencem ao chamador e usam heap_caps_free.
esp_err_t lume_audio_export_wav(uint8_t **data,size_t *length);
esp_err_t lume_audio_load_wav(const uint8_t *data,size_t length);

esp_err_t lume_audio_alert_begin(void);
esp_err_t lume_audio_alert_step(bool *finished);
