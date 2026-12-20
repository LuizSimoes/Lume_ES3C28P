#include <assert.h>
#include <stdio.h>
#include "../main/audio_levels.h"

static void test_measured_voice(void)
{
    int16_t samples[] = {1414, 100, -1214, -100, 1414, 100, -1214, -100};
    lume_level_stats_t stats = lume_levels_analyze(samples, 4);
    assert(stats.mean[0] == 100 && stats.peak[0] == 1314);
    assert(stats.energy[0] > stats.energy[1]);
    lume_level_result_t result = lume_levels_normalize(samples, 4, &stats);
    assert(result.channel == 0 && result.peak >= 21999 && result.peak <= 22000);
    assert(result.gain_q12 > 16 * LUME_GAIN_ONE && result.gain_q12 < 17 * LUME_GAIN_ONE);
    assert(samples[0] == samples[1] && samples[2] == samples[3]);
}

static void test_cap_and_silence(void)
{
    int16_t quiet[] = {100, 250, -100, -250, 100, 250, -100, -250};
    lume_level_stats_t stats = lume_levels_analyze(quiet, 4);
    lume_level_result_t result = lume_levels_normalize(quiet, 4, &stats);
    assert(result.channel == 1 && result.gain_q12 == LUME_MAX_GAIN * LUME_GAIN_ONE);
    assert(result.peak == 6000 && lume_levels_rms(result.energy, 4) == 6000);
    int16_t silence[] = {300, 300, 300, 300};
    stats = lume_levels_analyze(silence, 2);
    result = lume_levels_normalize(silence, 2, &stats);
    assert(result.peak == 0 && result.gain_q12 == LUME_GAIN_ONE);
}

static void test_clipping(void)
{
    int16_t samples[] = {32767, 0, -32768, 0};
    lume_level_stats_t stats = lume_levels_analyze(samples, 2);
    assert(stats.clipped[0] == 2 && stats.clipped[1] == 0);
    lume_level_result_t result = lume_levels_normalize(samples, 2, &stats);
    assert(result.peak <= 22000);
}

static void test_voice_enhancement(void)
{
    int16_t samples[480 * 2];
    lume_level_result_t result = {0};
    for (int i = 0; i < 480; ++i) {
        samples[2*i] = samples[2*i+1] = i % 2 ? 8000 : -8000;
    }
    assert(lume_levels_enhance(samples, 480, 1000, LUME_GAIN_ONE, &result));
    assert(result.peak >= 19999 && result.peak <= 20000);
    for (int i = 0; i < 480; ++i) {
        samples[2*i] = samples[2*i+1] = i % 2 ? 1000 : -1000;
    }
    assert(lume_levels_enhance(samples, 480, 1000, LUME_GAIN_ONE, &result));
    assert(result.peak <= 451 && result.peak >= 449);
    for (int i = 0; i < 480; ++i) {
        samples[2*i] = samples[2*i+1] = i % 2 ? 22000 : -22000;
    }
    assert(lume_levels_enhance(samples, 480, 100, LUME_GAIN_ONE, &result));
    assert(result.peak <= LUME_LIMIT_PEAK && result.peak >= LUME_LIMIT_PEAK - 1);
    assert(!lume_levels_enhance(samples, 160001, 100, LUME_GAIN_ONE, &result));
}

static void test_fixed_gain(void)
{
    int16_t samples[]={1000,5,100,5,-100,5,30000,5,-30000,5};
    lume_levels_boost_fixed(samples,5,5*LUME_GAIN_ONE/4);
    assert(samples[0]==1250 && samples[1]==1250);
    assert(samples[2]==125 && samples[3]==125);
    assert(samples[4]==-125 && samples[5]==-125);
    assert(samples[6]==LUME_LIMIT_PEAK && samples[8]==-LUME_LIMIT_PEAK);
    lume_levels_boost_fixed(samples,5,-1);
    assert(samples[0]==1250);
}

int main(void)
{
    test_fixed_gain();
    test_measured_voice();
    test_cap_and_silence();
    test_clipping();
    test_voice_enhancement();
    puts("Testes de audio: OK");
    return 0;
}
