#pragma once
#include <stddef.h>
#include <stdint.h>

enum { LUME_AUDIO_CHANNELS = 2, LUME_GAIN_ONE = 4096, LUME_MAX_GAIN = 24,
       LUME_TARGET_PEAK = 22000, LUME_LIMIT_PEAK = 30000 };

typedef struct {
    int32_t mean[LUME_AUDIO_CHANNELS];
    int peak[LUME_AUDIO_CHANNELS];
    uint64_t energy[LUME_AUDIO_CHANNELS];
    unsigned clipped[LUME_AUDIO_CHANNELS];
} lume_level_stats_t;

typedef struct {
    int channel;
    int32_t gain_q12;
    int peak;
    uint64_t energy;
} lume_level_result_t;

lume_level_stats_t lume_levels_analyze(const int16_t *samples, size_t frames);
lume_level_result_t lume_levels_normalize(int16_t *samples, size_t frames,
                                         const lume_level_stats_t *stats);
int lume_levels_rms(uint64_t energy, size_t frames);
int lume_levels_enhance(int16_t *samples, size_t frames, int noise_rms,
                        int32_t base_gain_q12, lume_level_result_t *result);
// Ganho constante para preservar sílabas de baixa energia na reprodução de teste.
void lume_levels_boost_fixed(int16_t *samples,size_t frames,int gain_q12);
