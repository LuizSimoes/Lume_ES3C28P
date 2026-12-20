#include "audio.h"
#include "audio_levels.h"
#include "melody.h"
#include "alert_tone.h"
#include "wav.h"
#include "settings.h"
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/i2s_std.h"
#include "es8311.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum { RATE = 16000, SECONDS = 10, CHANNELS = 2, AMP = 1,
       FRAMES = RATE * SECONDS, REPLY_FRAMES = RATE * 20,
       AUDIO_BYTES = REPLY_FRAMES * CHANNELS * sizeof(int16_t) };
static const char *TAG = "lume_audio";
static i2s_chan_handle_t tx, rx;
static int16_t *recording;
static volatile uint32_t rx_overflows;
static uint32_t last_rx_overflows;
static bool IRAM_ATTR on_rx_overflow(i2s_chan_handle_t channel,i2s_event_data_t *event,void *ctx)
{
    (void)channel; (void)event; (void)ctx;
    ++rx_overflows;
    return false;
}


static esp_err_t set_codec_volume(es8311_handle_t codec, lume_volume_t volume)
{
    static const int settings[LUME_VOLUME_COUNT] = {68, 73, 75};
    static const uint8_t registers[LUME_VOLUME_COUNT] = {0xad, 0xb9, 0xbf};
    if ((unsigned)volume >= LUME_VOLUME_COUNT) return ESP_ERR_INVALID_ARG;
    esp_err_t err = es8311_voice_volume_set(codec, settings[volume], NULL);
    uint8_t reg = 0x32, value = 0;
    if (err == ESP_OK) {
        err = i2c_master_write_read_device(I2C_NUM_0, 0x18, &reg, 1, &value, 1,
                                           pdMS_TO_TICKS(100));
    }
    if (err == ESP_OK && value != registers[volume]) err = ESP_ERR_INVALID_RESPONSE;
    if (err == ESP_OK) ESP_LOGI(TAG, "Volume=%d DAC reg=0x%02x", volume, value);
    return err;
}

esp_err_t lume_audio_init(void)
{
    const gpio_config_t amp = { .pin_bit_mask = 1ULL << AMP, .mode = GPIO_MODE_OUTPUT };
    esp_err_t err = gpio_config(&amp);
    if (err == ESP_OK) err = gpio_set_level(AMP, 1);
    if (err != ESP_OK) return err;

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.auto_clear = true;
    channel.dma_desc_num = 8;
    err = i2s_new_channel(&channel, &tx, &rx);
    if (err != ESP_OK) return err;
    const i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = GPIO_NUM_4, .bclk = GPIO_NUM_5, .ws = GPIO_NUM_7,
                      .dout = GPIO_NUM_8, .din = GPIO_NUM_6 },
    };
    err = i2s_channel_init_std_mode(tx, &config);
    if (err == ESP_OK) err = i2s_channel_init_std_mode(rx, &config);
    if (err == ESP_OK) {
        const i2s_event_callbacks_t callbacks={.on_recv_q_ovf=on_rx_overflow};
        err=i2s_channel_register_event_callback(rx,&callbacks,NULL);
    }
    if (err == ESP_OK) err = i2s_channel_enable(tx);
    if (err != ESP_OK) return err;

    es8311_handle_t codec = es8311_create(I2C_NUM_0, 0x18);
    if (!codec) return ESP_ERR_NO_MEM;
    const es8311_clock_config_t clocks = {
        .mclk_from_mclk_pin = true, .mclk_frequency = RATE * 256, .sample_frequency = RATE,
    };
    err = es8311_init(codec, &clocks, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16);
    if (err == ESP_OK) err = es8311_microphone_config(codec, false);
    if (err == ESP_OK) err = es8311_microphone_gain_set(codec, ES8311_MIC_GAIN_24DB);
    // 0xbf corresponde a 0 dB no DAC.
    if (err == ESP_OK) err = set_codec_volume(codec, (lume_volume_t)lume_settings_volume());
    if (err == ESP_OK) err = es8311_voice_mute(codec, false);
    es8311_delete(codec);
    if (err != ESP_OK) return err;

    recording = heap_caps_malloc(AUDIO_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!recording) recording = heap_caps_malloc(AUDIO_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    return recording ? ESP_OK : ESP_ERR_NO_MEM;
}

static size_t captured, played;
static bool capturing, playing, melody_mode, alert_mode;
static lume_alert_t alert;
static lume_melody_t melody;
static int read_failures;
enum { STREAM_CHUNK=LUME_AUDIO_CHUNK, PRE_FRAMES=5120 };
static int16_t *pre_roll;
static size_t pre_count, pre_head;
static bool streaming, stream_committed;

esp_err_t lume_audio_volume(int volume)
{
    es8311_handle_t codec=es8311_create(I2C_NUM_0,0x18);
    if (!codec) return ESP_ERR_NO_MEM;
    esp_err_t e=set_codec_volume(codec,(lume_volume_t)volume);
    es8311_delete(codec);
    return e;
}
void lume_audio_abort(void)
{
    if (capturing) i2s_channel_disable(rx);
    if (playing) gpio_set_level(AMP,1);
    capturing=playing=melody_mode=alert_mode=streaming=stream_committed=false;
    if (pre_roll && pre_count) memset(pre_roll,0,PRE_FRAMES*CHANNELS*sizeof(int16_t));
    pre_count=pre_head=0;
    if (recording && captured) memset(recording,0,captured*CHANNELS*sizeof(int16_t));
    captured=played=0; read_failures=0;
}
esp_err_t lume_audio_capture_begin(void)
{
    if (!recording || capturing || playing) return ESP_ERR_INVALID_STATE;
    lume_audio_abort();
    rx_overflows=0; last_rx_overflows=0;
    esp_err_t e=i2s_channel_enable(rx);
    if (e==ESP_OK) capturing=true;
    return e;
}
esp_err_t lume_audio_capture_step(bool *full)
{
    if (!capturing || !full) return ESP_ERR_INVALID_STATE;
    size_t frames=FRAMES-captured;
    if (frames>256) frames=256;
    if (!frames) { *full=true; return ESP_OK; }
    size_t bytes=0;
    esp_err_t e=i2s_channel_read(rx,recording+captured*CHANNELS,
                                 frames*CHANNELS*sizeof(int16_t),&bytes,40);
    if (bytes%(CHANNELS*sizeof(int16_t))) return ESP_FAIL;
    captured+=bytes/(CHANNELS*sizeof(int16_t));
    if (e!=ESP_OK && e!=ESP_ERR_TIMEOUT) return e;
    if (!bytes && ++read_failures>20) return ESP_ERR_TIMEOUT;
    if (bytes) read_failures=0;
    *full=captured>=FRAMES;
    return ESP_OK;
}
esp_err_t lume_audio_capture_finish(void)
{
    if (!capturing) return ESP_ERR_INVALID_STATE;
    esp_err_t e=i2s_channel_disable(rx);
    capturing=false;
    last_rx_overflows=rx_overflows;
    if (last_rx_overflows)
        ESP_LOGW(TAG,"I2S RX: %u buffers sobrescritos durante a captura",(unsigned)last_rx_overflows);
    if (e!=ESP_OK || captured<1600) { lume_audio_abort(); return e==ESP_OK?ESP_ERR_INVALID_SIZE:e; }
    lume_level_stats_t stats=lume_levels_analyze(recording,captured);
    lume_level_result_t result=lume_levels_normalize(recording,captured,&stats);
    // Ganho uniforme evita atenuar sílabas fracas com uma porta de ruído variável.
    lume_levels_boost_fixed(recording,captured,5*LUME_GAIN_ONE/4);
    ESP_LOGI(TAG,"Audio local pronto, quadros=%u pico_base=%d perdas_rx=%u",
             (unsigned)captured,result.peak,(unsigned)last_rx_overflows);
    return ESP_OK;
}
esp_err_t lume_audio_play_begin(void)
{
    if (!captured || capturing || playing) return ESP_ERR_INVALID_STATE;
    esp_err_t e=gpio_set_level(AMP,0);
    if (e==ESP_OK) { playing=true; played=0; }
    return e;
}
esp_err_t lume_audio_play_step(bool *finished)
{
    if (!playing || melody_mode || alert_mode || !finished) return ESP_ERR_INVALID_STATE;
    size_t frames=captured-played;
    if (frames>256) frames=256;
    if (!frames) {
        vTaskDelay(pdMS_TO_TICKS(120));
        gpio_set_level(AMP,1); playing=false; *finished=true;
        return ESP_OK;
    }
    size_t bytes=0, wanted=frames*CHANNELS*sizeof(int16_t);
    esp_err_t e=i2s_channel_write(tx,recording+played*CHANNELS,wanted,&bytes,40);
    if (e!=ESP_OK || bytes!=wanted) return e==ESP_OK?ESP_FAIL:e;
    played+=frames; *finished=false;
    return ESP_OK;
}
esp_err_t lume_audio_melody_begin(void)
{
    if (capturing || playing || !tx) return ESP_ERR_INVALID_STATE;
    lume_audio_abort();
    esp_err_t e=gpio_set_level(AMP,0);
    if (e==ESP_OK) { memset(&melody,0,sizeof(melody)); playing=melody_mode=true; }
    return e;
}
esp_err_t lume_audio_melody_step(bool *finished)
{
    static int16_t data[256*CHANNELS];
    if (!playing || !melody_mode || !finished) return ESP_ERR_INVALID_STATE;
    size_t frames=lume_melody_render(&melody,data,256);
    if (!frames) {
        vTaskDelay(pdMS_TO_TICKS(120));
        gpio_set_level(AMP,1); playing=melody_mode=false; *finished=true;
        return ESP_OK;
    }
    size_t bytes=0, wanted=frames*CHANNELS*sizeof(int16_t);
    esp_err_t e=i2s_channel_write(tx,data,wanted,&bytes,40);
    *finished=false;
    return e==ESP_OK && bytes!=wanted?ESP_FAIL:e;
}
esp_err_t lume_audio_alert_begin(void)
{
    if (capturing || playing || !tx) return ESP_ERR_INVALID_STATE;
    lume_audio_abort();
    esp_err_t e=gpio_set_level(AMP,0);
    if (e==ESP_OK) { alert=(lume_alert_t){0}; playing=alert_mode=true; }
    return e;
}
esp_err_t lume_audio_alert_step(bool *finished)
{
    static int16_t data[256*CHANNELS];
    if (!playing || !alert_mode || !finished) return ESP_ERR_INVALID_STATE;
    size_t frames=lume_alert_render(&alert,data,256);
    if (!frames) {
        vTaskDelay(pdMS_TO_TICKS(120)); gpio_set_level(AMP,1);
        playing=alert_mode=false; *finished=true; return ESP_OK;
    }
    size_t bytes=0,wanted=frames*CHANNELS*sizeof(int16_t);
    esp_err_t e=i2s_channel_write(tx,data,wanted,&bytes,40);
    *finished=false;
    return e==ESP_OK && bytes!=wanted?ESP_FAIL:e;
}

esp_err_t lume_audio_notice(void)
{
    static const int16_t wave[16]={0,459,849,1109,1200,1109,849,459,0,-459,-849,-1109,-1200,-1109,-849,-459};
    static int16_t data[256*2];
    esp_err_t e=gpio_set_level(AMP,0);
    if (e!=ESP_OK) return e;
    for (int i=0;i<256;++i) data[2*i]=data[2*i+1]=wave[i%16]*10;
    vTaskDelay(pdMS_TO_TICKS(40));
    for (int i=0;i<20 && e==ESP_OK;++i) {
        size_t written=0;
        e=i2s_channel_write(tx,data,sizeof(data),&written,1000);
        if (e==ESP_OK && written!=sizeof(data)) e=ESP_FAIL;
    }
    vTaskDelay(pdMS_TO_TICKS(120)); gpio_set_level(AMP,1);
    return e;
}

esp_err_t lume_audio_stream_begin(void)
{
    if (!pre_roll) {
        pre_roll=heap_caps_malloc(PRE_FRAMES*CHANNELS*sizeof(int16_t),
                                  MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if (!pre_roll) pre_roll=heap_caps_malloc(PRE_FRAMES*CHANNELS*sizeof(int16_t),
                                                 MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    }
    if (!pre_roll) return ESP_ERR_NO_MEM;
    esp_err_t e=lume_audio_capture_begin();
    if (e==ESP_OK) streaming=true;
    return e;
}

esp_err_t lume_audio_stream_step(lume_audio_frame_t *frame)
{
    return lume_audio_stream_step_mono(frame,NULL,0,NULL);
}

void lume_audio_stream_clear_preroll(void)
{
    if (!stream_committed && pre_roll) {
        memset(pre_roll,0,PRE_FRAMES*CHANNELS*sizeof(int16_t));
        pre_count=pre_head=0;
    }
}

esp_err_t lume_audio_stream_step_mono(lume_audio_frame_t *frame,int16_t *mono,size_t capacity,size_t *count)
{
    static int16_t chunk[STREAM_CHUNK*CHANNELS];
    if (!frame || !streaming || !capturing) return ESP_ERR_INVALID_STATE;
    size_t bytes=0;
    esp_err_t e=i2s_channel_read(rx,chunk,sizeof(chunk),&bytes,40);
    if (e!=ESP_OK && e!=ESP_ERR_TIMEOUT) return e;
    if (bytes%(CHANNELS*sizeof(int16_t))) return ESP_FAIL;
    size_t n=bytes/(CHANNELS*sizeof(int16_t));
    if (count) *count=0;
    if (mono && (!count || capacity<n)) return ESP_ERR_INVALID_SIZE;
    if (mono) {
        for (size_t i=0;i<n;++i) mono[i]=chunk[CHANNELS*i];
        *count=n;
    }
    *frame=(lume_audio_frame_t){0};
    if (!n) return ++read_failures>20?ESP_ERR_TIMEOUT:ESP_OK;
    read_failures=0;
    lume_level_stats_t stats=lume_levels_analyze(chunk,n);
    uint64_t energy=stats.energy[0]>stats.energy[1]?stats.energy[0]:stats.energy[1];
    frame->rms=lume_levels_rms(energy,n);
    frame->duration_ms=(int)((n*1000+RATE/2)/RATE);
    if (frame->duration_ms<1) frame->duration_ms=1;
    if (stream_committed) {
        size_t count=n;
        if (count>FRAMES-captured) count=FRAMES-captured;
        memcpy(recording+captured*CHANNELS,chunk,count*CHANNELS*sizeof(int16_t));
        captured+=count;
        frame->full=captured>=FRAMES;
    } else {
        for (size_t i=0;i<n;++i) {
            memcpy(pre_roll+pre_head*CHANNELS,chunk+i*CHANNELS,CHANNELS*sizeof(int16_t));
            pre_head=(pre_head+1)%PRE_FRAMES;
            if (pre_count<PRE_FRAMES) ++pre_count;
        }
    }
    memset(chunk,0,bytes);
    return ESP_OK;
}

esp_err_t lume_audio_stream_commit(void)
{
    if (!streaming || !capturing || stream_committed || !pre_count) return ESP_ERR_INVALID_STATE;
    size_t start=(pre_head+PRE_FRAMES-pre_count)%PRE_FRAMES;
    for (size_t i=0;i<pre_count;++i)
        memcpy(recording+i*CHANNELS,pre_roll+((start+i)%PRE_FRAMES)*CHANNELS,
               CHANNELS*sizeof(int16_t));
    captured=pre_count;
    memset(pre_roll,0,PRE_FRAMES*CHANNELS*sizeof(int16_t));
    pre_count=pre_head=0; stream_committed=true;
    return ESP_OK;
}

esp_err_t lume_audio_stream_finish(void)
{
    if (!streaming || !stream_committed) return ESP_ERR_INVALID_STATE;
    streaming=stream_committed=false;
    return lume_audio_capture_finish();
}

uint32_t lume_audio_stream_overflows(void) { return rx_overflows; }

esp_err_t lume_audio_export_wav(uint8_t **data,size_t *length)
{
    if (!data || !length || !recording || !captured || capturing) return ESP_ERR_INVALID_STATE;
    size_t n=44+captured*2;
    uint8_t *out=heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!out) return ESP_ERR_NO_MEM;
    lume_wav_header(out,RATE,1,captured);
    for (size_t i=0;i<captured;++i) {
        uint16_t v=(uint16_t)recording[i*CHANNELS];
        out[44+2*i]=(uint8_t)v; out[45+2*i]=(uint8_t)(v>>8);
    }
    *data=out; *length=n;
    return ESP_OK;
}

esp_err_t lume_audio_load_wav(const uint8_t *data,size_t length)
{
    lume_wav_t wav;
    if (!recording || capturing || playing || !lume_wav_parse(data,length,&wav))
        return ESP_ERR_INVALID_RESPONSE;
    uint64_t frames=(uint64_t)wav.frames*RATE/wav.rate;
    if (!frames || frames>REPLY_FRAMES) return ESP_ERR_INVALID_SIZE;
    for (size_t i=0;i<(size_t)frames;++i) {
        uint64_t pos=(uint64_t)i*wav.rate;
        size_t a=(size_t)(pos/RATE);
        unsigned fraction=(unsigned)(pos%RATE);
        int32_t s0=lume_wav_sample(&wav,a);
        int32_t s1=a+1<wav.frames?lume_wav_sample(&wav,a+1):s0;
        int16_t sample=(int16_t)(s0+(s1-s0)*(int32_t)fraction/RATE);
        recording[CHANNELS*i]=recording[CHANNELS*i+1]=sample;
    }
    captured=(size_t)frames;
    return ESP_OK;
}
