#include "audio_levels.h"
#include <math.h>
#include <stdlib.h>

lume_level_stats_t lume_levels_analyze(const int16_t *samples, size_t frames)
{
    lume_level_stats_t stats = {0};
    if (!samples || !frames) return stats;
    int64_t sum[LUME_AUDIO_CHANNELS] = {0};
    for (size_t i = 0; i < frames; ++i) {
        for (int ch = 0; ch < LUME_AUDIO_CHANNELS; ++ch) {
            int value = samples[i * LUME_AUDIO_CHANNELS + ch];
            sum[ch] += value;
            if (value >= 32760 || value <= -32760) ++stats.clipped[ch];
        }
    }
    for (int ch = 0; ch < LUME_AUDIO_CHANNELS; ++ch) {
        stats.mean[ch] = (int32_t)(sum[ch] / (int64_t)frames);
    }
    for (size_t i = 0; i < frames; ++i) {
        for (int ch = 0; ch < LUME_AUDIO_CHANNELS; ++ch) {
            int value = (int)samples[i * LUME_AUDIO_CHANNELS + ch] - stats.mean[ch];
            int magnitude = abs(value);
            if (magnitude > stats.peak[ch]) stats.peak[ch] = magnitude;
            stats.energy[ch] += (int64_t)value * value;
        }
    }
    return stats;
}

lume_level_result_t lume_levels_normalize(int16_t *samples, size_t frames,
                                         const lume_level_stats_t *stats)
{
    lume_level_result_t result = {0};
    if (!samples || !stats || !frames) return result;
    int ch = stats->energy[1] > stats->energy[0] ? 1 : 0;
    int peak = stats->peak[ch];
    int32_t gain = peak >= 100 ? (LUME_TARGET_PEAK * LUME_GAIN_ONE) / peak : LUME_GAIN_ONE;
    if (gain > LUME_MAX_GAIN * LUME_GAIN_ONE) gain = LUME_MAX_GAIN * LUME_GAIN_ONE;
    result.channel = ch;
    result.gain_q12 = gain;
    for (size_t i = 0; i < frames; ++i) {
        int centered = (int)samples[i * LUME_AUDIO_CHANNELS + ch] - stats->mean[ch];
        int64_t value = (int64_t)centered * gain / LUME_GAIN_ONE;
        if (value > 32767) value = 32767;
        if (value < -32768) value = -32768;
        samples[i * LUME_AUDIO_CHANNELS] = (int16_t)value;
        samples[i * LUME_AUDIO_CHANNELS + 1] = (int16_t)value;
        int magnitude = abs((int)value);
        if (magnitude > result.peak) result.peak = magnitude;
        result.energy += value * value;
    }
    return result;
}

int lume_levels_rms(uint64_t energy, size_t frames)
{
    return frames ? (int)(sqrt((double)energy / (double)frames) + 0.5) : 0;
}

// Processamento offline em blocos de 10 ms, a 16 kHz. Uso único por vez.
int lume_levels_enhance(int16_t *samples, size_t frames, int noise_rms,
                        int32_t base_gain_q12, lume_level_result_t *result)
{
    enum { BLOCK = 160, MAX_BLOCKS = 1000 };
    static float gates[MAX_BLOCKS], gains[MAX_BLOCKS];
    if (!samples || !result || !frames || frames > BLOCK * MAX_BLOCKS ||
        noise_rms < 0 || base_gain_q12 < 0) return 0;
    size_t blocks = (frames + BLOCK - 1) / BLOCK;
    float noise = (float)noise_rms * ((float)base_gain_q12 / LUME_GAIN_ONE);
    for (size_t b = 0; b < blocks; ++b) {
        size_t begin = b * BLOCK, end = begin + BLOCK;
        if (end > frames) end = frames;
        float energy = 0;
        for (size_t i = begin; i < end; ++i) {
            float value = samples[i * LUME_AUDIO_CHANNELS];
            energy += value * value;
        }
        float rms = sqrtf(energy / (float)(end - begin));
        float t = noise > 0 ? (rms / noise - 1.35f) / 1.25f : 1.0f;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        t = t * t * (3.0f - 2.0f * t);
        gates[b] = 0.18f + 0.82f * t;
    }
    float gate = gates[0], previous = 0;
    for (size_t b = 0; b < blocks; ++b) {
        size_t begin = b * BLOCK, end = begin + BLOCK;
        if (end > frames) end = frames;
        float target = gates[b];
        // Antecipar a abertura em 10 ms ajuda a preservar o início das sílabas.
        if (b + 1 < blocks && gates[b + 1] > target) target = gates[b + 1];
        gate += (target - gate) * (target > gate ? 0.75f : 0.12f);
        int peak = 0;
        for (size_t i = begin; i < end; ++i) {
            int value = abs((int)samples[i * LUME_AUDIO_CHANNELS]);
            if (value > peak) peak = value;
        }
        float gain = 2.5f * gate;
        if (peak && gain * peak > LUME_LIMIT_PEAK) gain = (float)LUME_LIMIT_PEAK / peak;
        if (b && gain > previous) gain = previous + 0.18f * (gain - previous);
        gains[b] = previous = gain;
    }
    int channel = result->channel;
    *result = (lume_level_result_t){.channel = channel};
    for (size_t b = 0; b < blocks; ++b) {
        size_t begin = b * BLOCK, end = begin + BLOCK;
        if (end > frames) end = frames;
        float start = gains[b], finish = gains[b];
        if (b && gains[b - 1] < start) start = gains[b - 1];
        if (b + 1 < blocks && gains[b + 1] < finish) finish = gains[b + 1];
        float step = (finish - start) / (float)(end - begin);
        for (size_t i = begin; i < end; ++i) {
            float gain = start + step * (float)(i - begin);
            int value = (int)(samples[i * LUME_AUDIO_CHANNELS] * gain);
            if (value > LUME_LIMIT_PEAK) value = LUME_LIMIT_PEAK;
            if (value < -LUME_LIMIT_PEAK) value = -LUME_LIMIT_PEAK;
            samples[i * LUME_AUDIO_CHANNELS] = (int16_t)value;
            samples[i * LUME_AUDIO_CHANNELS + 1] = (int16_t)value;
            if (abs(value) > result->peak) result->peak = abs(value);
            result->energy += (int64_t)value * value;
        }
    }
    return 1;
}

void lume_levels_boost_fixed(int16_t *samples,size_t frames,int gain_q12)
{
    if (!samples || gain_q12<0 || gain_q12>2*LUME_GAIN_ONE) return;
    for (size_t i=0;i<frames;++i) {
        int32_t v=(int32_t)samples[2*i]*gain_q12/LUME_GAIN_ONE;
        if (v>LUME_LIMIT_PEAK) v=LUME_LIMIT_PEAK;
        if (v< -LUME_LIMIT_PEAK) v= -LUME_LIMIT_PEAK;
        samples[2*i]=samples[2*i+1]=(int16_t)v;
    }
}
