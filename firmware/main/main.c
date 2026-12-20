#include <stdbool.h>
#include <stdint.h>
#include "audio.h"
#include "cloud.h"
#include "calculator.h"
#include "local_words.h"
#include "provision.h"
#include "esp_heap_caps.h"
#include <string.h>
#include <stdio.h>
#include "battery.h"
#include "display.h"
#include "playback_worker.h"
#include "session.h"
#include "settings.h"
#include "time_service.h"
#include "time_intent.h"
#include "sleep.h"
#include "touch.h"
#include "ui.h"
#include "vad.h"
#include "wake.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG="lume_m28";
static int pending_due;
static lume_calc_t calc;
static bool calc_listening, calc_committed;
static uint64_t calc_listen_start;
static int train_token, train_sample;
static uint64_t last_clock_ms;
static lume_session_t session;
static lume_vad_t vad;
static ui_state_t ui;
static ui_view_t overlay=UI_HOME;
static bool wake_ready, audio_ready, streaming, playing, melody_playing, alert_playing, dirty=true, face_dirty, panel_dirty;
static int touch_map=-1;
static lume_point_t calibration_raw[3];
static uint64_t last_battery_ms;
static int wake_hold_ms;
static uint32_t wake_last_overflows;

static uint64_t ms_now(void) { return (uint64_t)esp_timer_get_time()/1000; }
static ui_view_t current_view(void)
{
    if (overlay!=UI_HOME) return overlay;
    switch (session.state) {
    case LUME_WINDOW: return UI_WINDOW;
    case LUME_WAIT_NAME: return UI_WAKE;
    case LUME_RECORD: return UI_LISTEN;
    case LUME_REPLY: return UI_PLAY;
    case LUME_MUTED: return UI_MUTED;
    default: return UI_HOME;
    }
}
static void stop_audio(void)
{
    lume_cloud_cancel(); ui.thinking=false;
    lume_playback_worker_stop();
    lume_audio_abort();
    streaming=playing=melody_playing=alert_playing=false;
}
static void error_view(const char *op,esp_err_t e)
{
    ESP_LOGE(TAG,"%s: %s",op,esp_err_to_name(e));
    stop_audio(); ui.notice[0]=0;
    lume_session_init(&session,ui.muted);
    overlay=UI_ERROR; dirty=true;
}
static void update_battery(unsigned elapsed)
{
    ui.battery_mv=lume_battery_read_mv();
    ui.percent=lume_battery_percent(ui.battery_mv);
    lume_battery_update(ui.battery_mv,elapsed);
    last_battery_ms=ms_now();
}
static void update_time_ui(void)
{
    lume_time_clock(ui.clock_text,sizeof(ui.clock_text));
    ui.timer_left=lume_time_timer_left();
    ui.alarm_active=lume_time_alarm_info(&ui.alarm_hour,&ui.alarm_minute);
}
static void time_alert(int due)
{
    calc_listening=calc_committed=false;
    stop_audio();
    lume_session_cancel(&session,ms_now());
    ui.answer_visible=false; ui.notice[0]=0;
    snprintf(ui.alert_text,sizeof(ui.alert_text),"%s",
             due==(LUME_DUE_TIMER|LUME_DUE_ALARM)?"TIMER E ALARME":
             due&LUME_DUE_ALARM?"ALARME":"TEMPORIZADOR");
    overlay=UI_TIME_ALERT; dirty=true;
    ESP_LOGI(TAG,"Aviso de tempo: %s",ui.alert_text);
    if (audio_ready && (due&LUME_DUE_TIMER)) {
        esp_err_t e=lume_audio_alert_begin();
        if (e==ESP_OK) e=lume_playback_worker_start_alert();
        if (e==ESP_OK) alert_playing=true;
        else {
            lume_audio_abort();
            ESP_LOGW(TAG,"Falha no som do temporizador: %s",esp_err_to_name(e));
        }
    } else if (audio_ready) lume_audio_notice();
}
static bool apply_time(const lume_time_command_t *cmd)
{
    esp_err_t e=lume_time_apply(cmd);
    if (e==ESP_OK) { update_time_ui(); return true; }
    ESP_LOGW(TAG,"Comando de tempo: %s",esp_err_to_name(e));
    return false;
}
static void timer_command_poll(void)
{
    lume_time_command_t c;
    if (!lume_cloud_timer_take(&c)) return;
    bool ok=false;
    if (session.state==LUME_REPLY) {
        if (c.action==LUME_TIMER_STATUS) ok=true;
        else if (c.action==LUME_TIMER_SET || c.action==LUME_TIMER_CANCEL) ok=apply_time(&c);
    }
    int remaining=lume_time_timer_left();
    if (ok) {
        lume_timer_message(&c,remaining,ui.answer,sizeof(ui.answer));
        ui.answer_visible=true; ui.answer_page=0; ui.thinking=false; dirty=true;
    }
    lume_cloud_timer_ack(ok,remaining);
}
static void calc_refresh(void)
{
    snprintf(ui.calc_text,sizeof(ui.calc_text),"%s",calc.error?"ERRO":calc.text);
}
static void calc_status(const char *message)
{
    snprintf(ui.calc_status,sizeof(ui.calc_status),"%s",message);
}
static void calc_key(char key)
{
    lume_calc_key(&calc,key); calc_refresh();
    calc_status(calc.error?"ERRO NA CONTA":"");
    dirty=true;
}
static void calc_stop_listen(void)
{
    if (calc_listening || streaming) stop_audio();
    calc_listening=calc_committed=false;
}
static void train_label(void)
{
    snprintf(ui.train_label,sizeof(ui.train_label),"%s",lume_word_label(train_token));
    ui.train_sample=train_sample+1;
}
static void act(ui_action_t a)
{
    uint64_t now=ms_now();
    esp_err_t e;
    switch (a) {
    case ACT_START:
        ui.answer[0]=ui.notice[0]=0; ui.answer_visible=false;
        if (!audio_ready) { error_view("Audio indisponivel",ESP_ERR_INVALID_STATE); break; }
        lume_session_start(&session,now); break;
    case ACT_MIC:
        stop_audio(); ui.answer[0]=ui.notice[0]=0; ui.answer_visible=false;
        lume_cloud_reset_history();
        if (session.state!=LUME_MUTED) {
            lume_session_mute(&session,true);
            e=lume_settings_set_mute(true);
            if (e!=ESP_OK) { error_view("Salvar silencio",e); break; }
        } else {
            if (!audio_ready) { error_view("Audio indisponivel",ESP_ERR_INVALID_STATE); break; }
            e=lume_settings_set_mute(false);
            if (e!=ESP_OK) { error_view("Reativar microfone",e); break; }
            lume_session_mute(&session,false);
            lume_session_start(&session,now);
            ESP_LOGI(TAG,"Microfone reativado");
        }
        overlay=UI_HOME; break;
    case ACT_MENU:
        stop_audio(); lume_session_cancel(&session,now);
        overlay=UI_MENU; break;
    case ACT_BACK:
        if (overlay==UI_CALC || overlay==UI_TRAIN) calc_stop_listen();
        if (melody_playing) stop_audio();
        overlay=overlay==UI_TRAIN?UI_CALC:
                (overlay==UI_TIMER_SETUP || overlay==UI_ALARM_SETUP)?UI_TIME:UI_HOME;
        calc_status(""); break;
    case ACT_CANCEL:
    case ACT_STOP:
        stop_audio(); lume_session_cancel(&session,now); overlay=UI_HOME; break;
    case ACT_SLEEP:
        stop_audio(); overlay=UI_SLEEP_CONFIRM; break;
    case ACT_CONFIRM_SLEEP:
        stop_audio();
        e=lume_sleep_enter();
        error_view("Suspensao",e); break;
    case ACT_VOLUME:
        if (!audio_ready) break;
        e=lume_audio_volume((ui.volume+1)%3);
        if (e==ESP_OK) e=lume_settings_set_volume((ui.volume+1)%3);
        if (e==ESP_OK) ui.volume=lume_settings_volume();
        else error_view("Volume",e);
        break;
    case ACT_CALIBRATE:
        stop_audio(); ui.calibration=0; overlay=UI_CALIBRATE; break;
    case ACT_MELODY:
        if (!audio_ready) break;
        if (melody_playing) { stop_audio(); break; }
        e=lume_audio_melody_begin();
        if (e==ESP_OK) e=lume_playback_worker_start(true);
        if (e==ESP_OK) { melody_playing=true; ESP_LOGI(TAG,"Melodia em reproducao"); }
        else error_view("Melodia",e);
        break;
    case ACT_TIME:
        update_time_ui(); overlay=UI_TIME; break;
    case ACT_TIMER_SETUP:
        ui.timer_edit=60; overlay=UI_TIMER_SETUP; break;
    case ACT_ALARM_SETUP:
        if (!lume_time_valid()) {
            error_view("Relogio nao sincronizado",ESP_ERR_INVALID_STATE);
            snprintf(ui.notice,sizeof(ui.notice),"SEM HORA");
            break;
        }
        {
            char clock[16]; int h=0,m=0;
            lume_time_clock(clock,sizeof(clock)); sscanf(clock,"%d:%d",&h,&m);
            if (++m>=60) { m=0; h=(h+1)%24; }
            ui.alarm_edit_hour=h; ui.alarm_edit_minute=m; overlay=UI_ALARM_SETUP;
        }
        break;
    case ACT_TIMER_MIN_DOWN: if (ui.timer_edit>60) ui.timer_edit-=60; else ui.timer_edit=1; break;
    case ACT_TIMER_MIN_UP: if (ui.timer_edit<=86340) ui.timer_edit+=60; break;
    case ACT_TIMER_SEC_DOWN: if (ui.timer_edit>1) --ui.timer_edit; break;
    case ACT_TIMER_SEC_UP: if (ui.timer_edit<86400) ++ui.timer_edit; break;
    case ACT_ALARM_HOUR_DOWN: ui.alarm_edit_hour=(ui.alarm_edit_hour+23)%24; break;
    case ACT_ALARM_HOUR_UP: ui.alarm_edit_hour=(ui.alarm_edit_hour+1)%24; break;
    case ACT_ALARM_MIN_DOWN: ui.alarm_edit_minute=(ui.alarm_edit_minute+59)%60; break;
    case ACT_ALARM_MIN_UP: ui.alarm_edit_minute=(ui.alarm_edit_minute+1)%60; break;
    case ACT_TIMER_TEST: {
        lume_time_command_t c={.action=LUME_TIMER_SET,.seconds=3};
        if (apply_time(&c)) overlay=UI_TIME;
        break;
    }
    case ACT_TIMER_SET: {
        lume_time_command_t c={.action=LUME_TIMER_SET,.seconds=ui.timer_edit};
        if (apply_time(&c)) overlay=UI_TIME;
        break;
    }
    case ACT_ALARM_SET: {
        lume_time_command_t c={.action=LUME_ALARM_SET,.hour=ui.alarm_edit_hour,
                               .minute=ui.alarm_edit_minute,.day=-1};
        if (apply_time(&c)) overlay=UI_TIME;
        break;
    }
    case ACT_TIMER_CANCEL: {
        lume_time_command_t c={.action=LUME_TIMER_CANCEL};
        apply_time(&c); break;
    }
    case ACT_ALARM_CANCEL: {
        lume_time_command_t c={.action=LUME_ALARM_CANCEL};
        apply_time(&c); break;
    }
    case ACT_CALC:
        stop_audio(); lume_session_cancel(&session,now);
        lume_calc_clear(&calc); calc_refresh(); calc_status("LOCAL");
        overlay=UI_CALC; break;
    case ACT_CALC_TRAIN:
        calc_stop_listen(); lume_words_train_begin();
        train_token=train_sample=0; train_label(); calc_status("");
        overlay=UI_TRAIN; break;
    case ACT_TRAIN_RESET:
        calc_stop_listen(); lume_words_train_begin();
        train_token=train_sample=0; train_label(); calc_status(""); break;
    case ACT_CALC_TALK:
        if (calc_listening) { calc_stop_listen(); calc_status("ESCUTA PARADA"); break; }
        if (ui.muted || !audio_ready) { calc_status("MIC INDISPONIVEL"); break; }
        if (overlay==UI_CALC && !lume_words_ready()) { calc_status("TOQUE EM TREINAR"); break; }
        calc_listening=true; calc_committed=false; calc_listen_start=now;
        calc_status("OUVINDO LOCAL"); break;
    case ACT_CALC_CLEAR: case ACT_CALC_DOT: case ACT_CALC_EQ:
    case ACT_CALC_ADD: case ACT_CALC_SUB: case ACT_CALC_MUL: case ACT_CALC_DIV:
    case ACT_CALC_0: case ACT_CALC_1: case ACT_CALC_2: case ACT_CALC_3: case ACT_CALC_4:
    case ACT_CALC_5: case ACT_CALC_6: case ACT_CALC_7: case ACT_CALC_8: case ACT_CALC_9: {
        calc_stop_listen();
        char key=0;
        if (a>=ACT_CALC_0 && a<=ACT_CALC_9) key=(char)('0'+a-ACT_CALC_0);
        else switch (a) {
        case ACT_CALC_CLEAR: key='C'; break; case ACT_CALC_DOT: key='.'; break;
        case ACT_CALC_EQ: key='='; break; case ACT_CALC_ADD: key='+'; break;
        case ACT_CALC_SUB: key='-'; break; case ACT_CALC_MUL: key='*'; break;
        case ACT_CALC_DIV: key='/'; break; default: break;
        }
        if (key) calc_key(key);
        break;
    }
    case ACT_ANSWER_FACE:
        ui.answer_visible=!ui.answer_visible; panel_dirty=true; break;
    case ACT_ANSWER_PREV:
        if (ui.answer_page>0) --ui.answer_page;
        panel_dirty=true; break;
    case ACT_ANSWER_NEXT:
        if (ui.answer_page+1<lume_ui_answer_pages(ui.answer)) ++ui.answer_page;
        panel_dirty=true; break;
    case ACT_DISMISS:
        if (overlay==UI_TIME_ALERT && alert_playing) stop_audio();
        ui.notice[0]=0; overlay=UI_HOME; break;
    default: return;
    }
    dirty=true;
}
static void calibrate(lume_point_t raw)
{
    calibration_raw[ui.calibration]=raw;
    if (++ui.calibration<3) { dirty=true; return; }
    lume_point_t target[3];
    for (int i=0;i<3;++i) lume_ui_cal_target(i,&target[i].x,&target[i].y);
    int map=lume_touch_fit(calibration_raw,target);
    if (map<0) {
        ESP_LOGW(TAG,"Calibracao fora da tolerancia");
        ui.calibration=0; dirty=true; return;
    }
    esp_err_t e=lume_settings_set_touch_map(map);
    if (e!=ESP_OK) { error_view("Salvar touch",e); return; }
    touch_map=map; overlay=UI_HOME; dirty=true;
}
static void finish_capture(bool valid)
{
    if (!valid) {
        stop_audio(); lume_session_record_done(&session,false,ms_now());
        dirty=true; return;
    }
    esp_err_t e=lume_audio_stream_finish();
    streaming=false;
    if (e!=ESP_OK) { error_view("Finalizar captura",e); return; }
    lume_session_record_done(&session,true,ms_now());
    uint8_t *wav=NULL; size_t length=0;
    e=lume_audio_export_wav(&wav,&length);
    lume_audio_abort();
    if (e!=ESP_OK) { error_view("Preparar pergunta",e); return; }
    e=lume_cloud_start(wav,length);
    if (e!=ESP_OK) {
        heap_caps_free(wav);
        error_view("Iniciar IA",e);
        snprintf(ui.notice,sizeof(ui.notice),"%s",e==ESP_ERR_NOT_FOUND?"CONFIGURE USB":e==ESP_ERR_INVALID_STATE?"AGUARDE":"SEM MEMORIA");
        return;
    }
    ui.thinking=true; ui.answer_visible=false; ui.notice[0]=0; dirty=true;
    ESP_LOGI(TAG,"Pergunta enviada ao trabalhador de IA");
}
static void cloud_poll(void)
{
    lume_cloud_result_t r={0};
    if (!lume_cloud_poll(&r)) return;
    ui.thinking=false;
    if (session.state!=LUME_REPLY) {
        if (r.wav) heap_caps_free(r.wav);
        return;
    }
    if (r.error!=LUME_CLOUD_OK) {
        error_view("Consulta Gemini",ESP_FAIL);
        snprintf(ui.notice,sizeof(ui.notice),"%s",lume_cloud_message(r.error));
        return;
    }
    if (r.command.action!=LUME_TIME_NONE && !apply_time(&r.command)) {
        snprintf(r.answer,sizeof(r.answer),"Não consegui configurar o aviso. Verifique o relógio.");
        if (r.wav) { heap_caps_free(r.wav); r.wav=NULL; }
        r.voice_error=LUME_CLOUD_FORMAT;
    }
    snprintf(ui.answer,sizeof(ui.answer),"%s",r.answer);
    ui.answer_visible=false; ui.answer_page=0; ui.notice[0]=0;
    if (r.timer_feedback) {
        if (r.wav) heap_caps_free(r.wav);
        ui.answer_visible=true;
        lume_session_reply_done(&session,ms_now());
        if (audio_ready) {
            esp_err_t e=lume_audio_notice();
            if (e!=ESP_OK) ESP_LOGW(TAG,"Som de confirmacao: %s",esp_err_to_name(e));
        }
        dirty=true;
        return;
    }
    esp_err_t e=ESP_FAIL;
    if (r.voice_error==LUME_CLOUD_OK && r.wav) {
        e=lume_audio_load_wav(r.wav,r.wav_len);
        if (e==ESP_OK) e=lume_audio_play_begin();
        if (e==ESP_OK) e=lume_playback_worker_start(false);
    }
    if (r.wav) heap_caps_free(r.wav);
    if (e==ESP_OK) { playing=true; ESP_LOGI(TAG,"Resposta em reproducao"); }
    else {
        lume_audio_abort();
        ui.answer_visible=true;
        lume_session_reply_done(&session,ms_now());
        snprintf(ui.notice,sizeof(ui.notice),"%s",r.voice_error!=LUME_CLOUD_OK?
                 lume_cloud_message(r.voice_error):"SEM VOZ");
        ESP_LOGW(TAG,"Resposta textual disponivel sem audio");
    }
    dirty=true;
}

static void calc_audio_poll(void)
{
    if (!calc_listening) return;
    if (ms_now()-calc_listen_start>8000 && !calc_committed) {
        calc_stop_listen(); calc_status("TEMPO ESGOTADO"); dirty=true; return;
    }
    if (!streaming) {
        esp_err_t e=lume_audio_stream_begin();
        if (e!=ESP_OK) { calc_listening=false; calc_status("ERRO NO MIC"); dirty=true; return; }
        streaming=true; lume_vad_init(&vad);
    }
    lume_audio_frame_t frame;
    esp_err_t e=lume_audio_stream_step(&frame);
    if (e!=ESP_OK) { calc_stop_listen(); calc_status("ERRO NO MIC"); dirty=true; return; }
    if (!frame.duration_ms) return;
    lume_vad_event_t event=lume_vad_step(&vad,frame.rms,frame.duration_ms);
    if (event==VAD_START) {
        if (lume_audio_stream_commit()!=ESP_OK) {
            calc_stop_listen(); calc_status("ERRO NO MIC"); dirty=true; return;
        }
        calc_committed=true;
    }
    if (!calc_committed || (event!=VAD_END_VALID && event!=VAD_END_SHORT && !frame.full)) return;
    uint8_t feature[LUME_WORD_FEATURE_BYTES], *wav=NULL; size_t length=0;
    e=event==VAD_END_SHORT?ESP_FAIL:lume_audio_stream_finish();
    if (e==ESP_OK) e=lume_audio_export_wav(&wav,&length);
    lume_audio_abort(); streaming=calc_listening=calc_committed=false;
    int ok=e==ESP_OK?lume_words_feature(wav,length,feature):-1;
    if (wav) {
        volatile uint8_t *p=wav; for (size_t i=0;i<length;++i) p[i]=0;
        heap_caps_free(wav);
    }
    if (ok!=0) { calc_status("REPITA A PALAVRA"); dirty=true; return; }
    if (overlay==UI_TRAIN) {
        if (!lume_words_train_add(train_token,train_sample,feature)) {
            calc_status("ERRO NO TREINO"); dirty=true; return;
        }
        if (++train_sample>=LUME_WORD_SAMPLES) { train_sample=0; ++train_token; }
        if (train_token>=LUME_WORD_COUNT) {
            e=lume_words_train_save(); overlay=UI_CALC;
            calc_status(e==ESP_OK?"VOZ SALVA":"FALHA AO SALVAR");
        } else { train_label(); calc_status("TOQUE EM FALAR"); }
    } else {
        int score=0,second=0;
        int token=lume_words_match(feature,&score,&second);
        ESP_LOGI(TAG,"Voz local: token=%d dist=%d segunda=%d",token,score,second);
        if (token<0) calc_status("REPITA A PALAVRA");
        else {
            char key=lume_word_key(token); calc_key(key);
            if (key!='=') {
                calc_listening=true; calc_listen_start=ms_now(); calc_status("OUVINDO LOCAL");
            }
        }
    }
    memset(feature,0,sizeof(feature)); dirty=true;
}

static void audio_poll(void)
{
    ui_view_t v=current_view();
    bool want_stream=v==UI_WINDOW || v==UI_LISTEN || v==UI_WAKE;
    if (streaming && !want_stream) stop_audio();
    if (want_stream && !streaming) {
        if (!audio_ready) { error_view("Audio indisponivel",ESP_ERR_INVALID_STATE); return; }
        if (v==UI_WAKE && !wake_ready) {
            error_view("Modelo Ola ESP indisponivel",ESP_ERR_INVALID_STATE); return;
        }
        if (v==UI_WAKE) lume_wake_clear_input();
        wake_hold_ms=0; wake_last_overflows=0;
        esp_err_t e=lume_audio_stream_begin();
        if (e!=ESP_OK) { error_view("Abrir microfone",e); return; }
        streaming=true; lume_vad_init(&vad);
        if (v==UI_WAKE) ESP_LOGI(TAG,"Escuta Ola ESP iniciada");
    }
    if (streaming) {
        static uint64_t last_meter;
        lume_audio_frame_t frame;
        static int16_t mono[LUME_AUDIO_CHUNK];
        size_t count=0;
        esp_err_t e=v==UI_WAKE
            ?lume_audio_stream_step_mono(&frame,mono,LUME_AUDIO_CHUNK,&count)
            :lume_audio_stream_step(&frame);
        if (e!=ESP_OK) { error_view("Captura",e); return; }
        if (!frame.duration_ms) return;
        uint64_t meter_now=ms_now();
        if (meter_now-last_meter>=1000) {
            if (v==UI_WAKE) {
                uint32_t lost=lume_audio_stream_overflows();
                if (lost!=wake_last_overflows) {
                    ESP_LOGW(TAG,"Escuta I2S perdas_rx=%u",(unsigned)lost);
                    wake_last_overflows=lost;
                }
            } else ESP_LOGI(TAG,"Audio rms=%d ruido=%d",frame.rms,vad.noise);
            last_meter=meter_now;
        }
        if (v==UI_WAKE) {
            if (lume_wake_feed(mono,count)) {
                ui.answer[0]=ui.notice[0]=0; ui.answer_visible=false;
                lume_session_wake(&session,ms_now());
                lume_audio_stream_clear_preroll();
                lume_vad_init(&vad);
                wake_hold_ms=160;
                face_dirty=true; dirty=true;
                ESP_LOGI(TAG,"Ola ESP detectado, janela de fala aberta");
            }
            return;
        }
        if (wake_hold_ms>0) {
            wake_hold_ms-=frame.duration_ms;
            if (wake_hold_ms<=0) lume_audio_stream_clear_preroll();
            return;
        }
        lume_vad_event_t event=lume_vad_step(&vad,frame.rms,frame.duration_ms);
        if (event==VAD_START && session.state==LUME_WINDOW) {
            ui.answer[0]=ui.notice[0]=0; ui.answer_visible=false; panel_dirty=true;
            e=lume_audio_stream_commit();
            if (e!=ESP_OK) { error_view("Pre-captura",e); return; }
            lume_session_speech(&session,ms_now());
            if (session.state!=LUME_RECORD) { stop_audio(); return; }
            face_dirty=true;
            ESP_LOGI(TAG,"Fala detectada");
        } else if (session.state==LUME_RECORD) {
            if (frame.full || event==VAD_END_VALID) finish_capture(true);
            else if (event==VAD_END_SHORT) {
                stop_audio(); lume_session_cancel(&session,ms_now()); dirty=true;
            }
        }
    }
    if (playing || melody_playing || alert_playing) {
        esp_err_t e;
        if (lume_playback_worker_poll(&e)) {
            bool reply=playing, alert=alert_playing;
            playing=melody_playing=alert_playing=false;
            lume_audio_abort();
            if (e!=ESP_OK) {
                if (alert) ESP_LOGW(TAG,"Reproducao do temporizador: %s",esp_err_to_name(e));
                else error_view("Reproducao",e);
                return;
            }
            if (reply) {
                lume_session_reply_done(&session,ms_now());
                ui.answer_visible=true;
            }
            dirty=true;
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG,"Boot M2.8 reset_reason=%d",(int)esp_reset_reason());
    esp_sleep_wakeup_cause_t cause=esp_sleep_get_wakeup_cause();
    lume_sleep_release_pins();
    gpio_set_direction(GPIO_NUM_45,GPIO_MODE_OUTPUT); gpio_set_level(GPIO_NUM_45,0);
    gpio_set_direction(GPIO_NUM_1,GPIO_MODE_OUTPUT); gpio_set_level(GPIO_NUM_1,1);
    esp_err_t bat=lume_battery_init();
    ui.battery_mv=bat==ESP_OK?lume_battery_read_mv():-1;
    ui.percent=lume_battery_percent(ui.battery_mv);
    lume_battery_update(ui.battery_mv,cause==ESP_SLEEP_WAKEUP_TIMER?60:0);
    esp_err_t settings=lume_settings_init();
    if (settings!=ESP_OK) ESP_LOGE(TAG,"NVS indisponivel: %s",esp_err_to_name(settings));
    lume_time_init(cause==ESP_SLEEP_WAKEUP_TIMER || cause==ESP_SLEEP_WAKEUP_EXT1);
    pending_due=lume_time_tick();
    if (cause==ESP_SLEEP_WAKEUP_TIMER && !lume_battery_pending() && !pending_due) {
        esp_err_t e=lume_sleep_enter();
        ESP_LOGW(TAG,"Retorno a suspensao falhou: %s",esp_err_to_name(e));
    }
    ui.muted=settings!=ESP_OK || lume_settings_muted();
    ui.volume=lume_settings_volume(); touch_map=lume_settings_touch_map();
    esp_err_t cloud=lume_cloud_init();
    if (cloud!=ESP_OK) ESP_LOGE(TAG,"Inicializar IA: %s",esp_err_to_name(cloud));
    else lume_cloud_network_start();
    esp_err_t usb=lume_provision_init();
    if (usb!=ESP_OK) ESP_LOGE(TAG,"Configuracao USB: %s",esp_err_to_name(usb));
    lume_session_init(&session,ui.muted);
    lume_words_init();
    esp_err_t lcd=lume_display_init();
    if (lcd!=ESP_OK) { ESP_LOGE(TAG,"LCD: %s",esp_err_to_name(lcd)); return; }
    esp_err_t touch=lume_touch_init();
    audio_ready=touch==ESP_OK && lume_audio_init()==ESP_OK;
    if (audio_ready) {
        esp_err_t worker=lume_playback_worker_init();
        if (worker!=ESP_OK) {
            audio_ready=false; ESP_LOGE(TAG,"Trabalhador de audio: %s",esp_err_to_name(worker));
        }
    }
    if (audio_ready) {
        esp_err_t wake=lume_wake_init();
        wake_ready=wake==ESP_OK;
        if (!wake_ready) ESP_LOGE(TAG,"Modelo de ativacao: %s",esp_err_to_name(wake));
    }
    if (touch!=ESP_OK) { overlay=UI_ERROR; ESP_LOGE(TAG,"Touch: %s",esp_err_to_name(touch)); }
    else {
        overlay=UI_BOOT; ui.view=current_view();
        lume_ui_draw(&ui,false); vTaskDelay(pdMS_TO_TICKS(2500));
        overlay=touch_map<0?UI_CALIBRATE:UI_HOME;
    }
    last_battery_ms=ms_now();
    bool was_pressed=false, mic_held=false;
    lume_point_t raw={0};
    ui_action_t pressed_action=ACT_NONE;
    ui_view_t pressed_view=current_view();
    while (1) {
        uint64_t now=ms_now();
        timer_command_poll();
        int due=pending_due|lume_time_tick(); pending_due=0;
        if (due) time_alert(due);
        if (overlay==UI_TIME && now-last_clock_ms>=1000) {
            update_time_ui(); last_clock_ms=now; dirty=true;
        }
        cloud_poll();
        lume_session_state_t previous=session.state;
        lume_session_tick(&session,now);
        if (previous!=session.state) {
            if (session.state==LUME_WAIT_NAME) ui.answer_visible=false;
            if (streaming) stop_audio();
            if (session.state==LUME_IDLE) {
                lume_cloud_reset_history();
                ui.answer[0]=ui.notice[0]=0; ui.answer_visible=false;
            }
            if (session.state==LUME_IDLE && overlay==UI_MENU) {
                stop_audio(); overlay=UI_HOME;
            }
            dirty=true;
            ESP_LOGI(TAG,"Sessao: %d -> %d",previous,session.state);
        }
        if (now-last_battery_ms>=10000) {
            int old=ui.percent;
            update_battery((unsigned)((now-last_battery_ms)/1000));
            if (old!=ui.percent) dirty=true;
        }
        if (lume_battery_pending() && current_view()==UI_HOME) {
            overlay=UI_FULL; lume_battery_ack(); dirty=true;
            if (audio_ready) lume_audio_notice();
        }
        bool pressed=false;
        esp_err_t e=touch==ESP_OK?lume_touch_read(&pressed,&raw):touch;
        if (e==ESP_OK) {
            if (pressed && !was_pressed) {
                pressed_view=current_view();
                pressed_action=ACT_NONE;
                if (pressed_view!=UI_CALIBRATE && touch_map>=0) {
                    lume_point_t p=lume_touch_map(raw,touch_map);
                    pressed_action=lume_ui_hit(pressed_view,p.x,p.y);
                    if (ui.answer[0] && (pressed_view==UI_WINDOW || pressed_view==UI_WAKE || pressed_view==UI_PLAY) &&
                        p.x>=8 && p.x<232 && p.y>=65 && p.y<256) {
                        if (!ui.answer_visible || p.y<222 || (p.x>=70 && p.x<170))
                            pressed_action=ACT_ANSWER_FACE;
                        else pressed_action=p.x<70?ACT_ANSWER_PREV:ACT_ANSWER_NEXT;
                    }
                    if (pressed_action==ACT_MIC) {
                        mic_held=true;
                        // Silenciar acontece no toque. Reativar acontece ao soltar.
                        if (session.state!=LUME_MUTED) {
                            act(ACT_MIC); pressed_action=ACT_NONE;
                            if (pressed_view!=UI_MENU) {
                                ui.view=current_view(); ui.muted=session.state==LUME_MUTED;
                                lume_ui_draw_mic(&ui);
                            }
                        }
                    }
                }
            }
            if (!pressed && was_pressed) {
                if (mic_held) {
                    mic_held=false;
                    if (pressed_action==ACT_MIC && pressed_view==current_view())
                        act(ACT_MIC);
                    pressed_action=ACT_NONE;
                } else if (pressed_view==current_view()) {
                    if (pressed_view==UI_CALIBRATE) calibrate(raw);
                    else if (pressed_action!=ACT_NONE) act(pressed_action);
                }
            }
            was_pressed=pressed;
        }
        // Uma falha de leitura nao conta como soltura do dedo.
        if (dirty && !streaming && !mic_held) {
            ui.view=current_view(); ui.muted=session.state==LUME_MUTED;
            e=lume_ui_draw(&ui,false);
            if (e!=ESP_OK) ESP_LOGW(TAG,"Tela: %s",esp_err_to_name(e));
            dirty=false; face_dirty=false; panel_dirty=false;
        } else if (panel_dirty && !mic_held) {
            ui.view=current_view(); ui.muted=session.state==LUME_MUTED;
            lume_ui_draw_panel(&ui); panel_dirty=false;
        } else if (face_dirty && !mic_held) {
            ui.view=current_view(); ui.muted=session.state==LUME_MUTED;
            lume_ui_draw_status(&ui); face_dirty=false;
        }
        if (!mic_held) {
            ui_view_t active=current_view();
            if (active==UI_CALC || active==UI_TRAIN) calc_audio_poll();
            else audio_poll();
        }
        ui_view_t v=current_view();
        if (!mic_held && !streaming && (v==UI_HOME || v==UI_WAKE || v==UI_PLAY)) {
            int phase=v==UI_PLAY?(int)((now/300)%4):(now%4000<160?3:0);
            if (phase!=ui.phase) {
                ui.phase=phase; ui.view=v;
                lume_ui_draw(&ui,true);
            }
        }
        if (!streaming && !playing && !melody_playing && !alert_playing) vTaskDelay(pdMS_TO_TICKS(15));
    }
}
