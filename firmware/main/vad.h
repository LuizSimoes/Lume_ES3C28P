#pragma once
#include <stdbool.h>
typedef enum { VAD_NONE, VAD_START, VAD_END_VALID, VAD_END_SHORT } lume_vad_event_t;
typedef struct {
    int noise, onset_ms, voice_ms, silence_ms;
    bool active;
} lume_vad_t;
void lume_vad_init(lume_vad_t *v);
lume_vad_event_t lume_vad_step(lume_vad_t *v,int rms,int duration_ms);
