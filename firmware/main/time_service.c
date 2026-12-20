#include "time_service.h"
#include "settings.h"
#include <time.h>
#include <stdio.h>
#include <sys/time.h>
#include <stdlib.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_timer.h"
#include "esp_log.h"

#define VALID_EPOCH 1735689600LL
#define MAX_TIMER 86400
#define RETAIN_MAGIC 0x4c554d37
static const char *TAG="lume_time";
static int64_t timer_end_us, alarm_epoch;
typedef struct { uint32_t magic; int64_t remaining_us, wall_us; } retained_t;
RTC_DATA_ATTR static retained_t retained;
static int64_t wall_us(void)
{
    struct timeval tv; gettimeofday(&tv,NULL);
    return (int64_t)tv.tv_sec*1000000+tv.tv_usec;
}
bool lume_time_valid(void) { return (int64_t)time(NULL)>=VALID_EPOCH; }
void lume_time_init(bool from_deep_sleep)
{
    setenv("TZ","BRT3",1); tzset();
    timer_end_us=0; alarm_epoch=lume_settings_alarm_get();
    if (from_deep_sleep && retained.magic==RETAIN_MAGIC && retained.remaining_us>0) {
        int64_t elapsed=wall_us()-retained.wall_us;
        if (elapsed<0) elapsed=0;
        timer_end_us=esp_timer_get_time()+retained.remaining_us-elapsed;
        if (timer_end_us<=0) timer_end_us=1;
    }
    memset(&retained,0,sizeof(retained));
}
bool lume_time_clock(char *out,int size)
{
    if (!out || size<=0) return false;
    if (!lume_time_valid()) { snprintf(out,size,"--:--"); return false; }
    time_t now=time(NULL); struct tm t;
    localtime_r(&now,&t); strftime(out,size,"%H:%M",&t); return true;
}
int lume_time_timer_left(void)
{
    if (!timer_end_us) return 0;
    int64_t left=timer_end_us-esp_timer_get_time();
    return left>0?(int)((left+999999)/1000000):0;
}
bool lume_time_alarm_info(int *hour,int *minute)
{
    if (!alarm_epoch || !lume_time_valid()) return false;
    time_t target=(time_t)alarm_epoch; struct tm t;
    localtime_r(&target,&t);
    if (hour) *hour=t.tm_hour;
    if (minute) *minute=t.tm_min;
    return true;
}
esp_err_t lume_time_apply(const lume_time_command_t *c)
{
    if (!c) return ESP_ERR_INVALID_ARG;
    switch (c->action) {
    case LUME_TIMER_SET:
        if (c->seconds<1 || c->seconds>MAX_TIMER) return ESP_ERR_INVALID_ARG;
        timer_end_us=esp_timer_get_time()+(int64_t)c->seconds*1000000;
        ESP_LOGI(TAG,"Temporizador: %d segundos",c->seconds); return ESP_OK;
    case LUME_TIMER_CANCEL:
        timer_end_us=0; ESP_LOGI(TAG,"Temporizador cancelado"); return ESP_OK;
    case LUME_ALARM_CANCEL: {
        esp_err_t e=lume_settings_alarm_set(0);
        if (e==ESP_OK) alarm_epoch=0;
        return e;
    }
    case LUME_ALARM_SET: {
        if (!lume_time_valid()) return ESP_ERR_INVALID_STATE;
        if (c->hour<0 || c->hour>23 || c->minute<0 || c->minute>59 ||
            (c->day< -1 || c->day>1)) return ESP_ERR_INVALID_ARG;
        time_t now=time(NULL); struct tm t; localtime_r(&now,&t);
        t.tm_hour=c->hour; t.tm_min=c->minute; t.tm_sec=0;
        if (c->day==1) ++t.tm_mday;
        time_t target=mktime(&t);
        if (c->day==-1 && target<=now) { ++t.tm_mday; target=mktime(&t); }
        if (target<=now) return ESP_ERR_INVALID_ARG;
        esp_err_t e=lume_settings_alarm_set((int64_t)target);
        if (e==ESP_OK) { alarm_epoch=(int64_t)target; ESP_LOGI(TAG,"Alarme: %02d:%02d",c->hour,c->minute); }
        return e;
    }
    default: return ESP_ERR_INVALID_ARG;
    }
}
int lume_time_tick(void)
{
    int due=0;
    if (timer_end_us && esp_timer_get_time()>=timer_end_us) {
        timer_end_us=0; due|=LUME_DUE_TIMER;
    }
    if (alarm_epoch && lume_time_valid() && (int64_t)time(NULL)>=alarm_epoch) {
        // Um alarme antigo de uma placa desligada há muito tempo não toca ao ligar.
        if ((int64_t)time(NULL)-alarm_epoch<=600) due|=LUME_DUE_ALARM;
        alarm_epoch=0;
        esp_err_t e=lume_settings_alarm_set(0);
        if (e!=ESP_OK) ESP_LOGW(TAG,"Falha ao limpar alarme: %s",esp_err_to_name(e));
    }
    return due;
}
void lume_time_sleep_prepare(void)
{
    int64_t left=timer_end_us?timer_end_us-esp_timer_get_time():0;
    retained=(retained_t){0};
    // Se vencer entre a programação do despertar e o sono, preserve o aviso.
    if (timer_end_us) retained=(retained_t){RETAIN_MAGIC,left>0?left:1,wall_us()};
}
uint64_t lume_time_sleep_us(void)
{
    int64_t delay=60000000;
    if (timer_end_us) {
        int64_t left=timer_end_us-esp_timer_get_time();
        if (left<delay) delay=left;
    }
    if (alarm_epoch && lume_time_valid()) {
        int64_t left=alarm_epoch*1000000-wall_us();
        if (left<delay) delay=left;
    }
    return delay>0?(uint64_t)delay:1000;
}
