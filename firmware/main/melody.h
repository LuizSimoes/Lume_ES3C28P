#pragma once
#include <stddef.h>
#include <stdint.h>

enum { LUME_MELODY_RATE = 16000 };
typedef struct {
    size_t note;
    uint32_t frame, phase, bass_phase;
} lume_melody_t;

// Produz quadros estéreo até o fim da composição.
size_t lume_melody_render(lume_melody_t *state, int16_t *stereo, size_t capacity);
