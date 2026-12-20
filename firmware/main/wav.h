#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    const uint8_t *samples;
    size_t frames;
    unsigned rate, channels;
} lume_wav_t;
void lume_wav_header(uint8_t header[44], unsigned rate, unsigned channels, size_t frames);
bool lume_wav_parse(const uint8_t *data, size_t length, lume_wav_t *wav);
int16_t lume_wav_sample(const lume_wav_t *wav, size_t index);
