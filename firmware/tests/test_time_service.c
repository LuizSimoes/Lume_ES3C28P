#include "time_service.h"
#include <assert.h>
#include <time.h>
#include <stdio.h>
#include <stdint.h>
static time_t wall=1767225600;
static int64_t mono=1000000, stored;
time_t time(time_t *out) { if (out) *out=wall; return wall; }
int64_t esp_timer_get_time(void) { return mono; }
int64_t lume_settings_alarm_get(void) { return stored; }
esp_err_t lume_settings_alarm_set(int64_t v) { stored=v; return ESP_OK; }
int main(void)
{
    lume_time_init(false); assert(lume_time_valid());
    char clock[16]; assert(lume_time_clock(clock,sizeof(clock)));
    lume_time_command_t c={.action=LUME_TIMER_SET,.seconds=2};
    assert(lume_time_apply(&c)==ESP_OK && lume_time_timer_left()==2);
    mono+=2000000; assert(lume_time_tick()==LUME_DUE_TIMER); assert(!lume_time_tick());
    c=(lume_time_command_t){.action=LUME_ALARM_SET,.hour=23,.minute=0,.day=-1};
    assert(lume_time_apply(&c)==ESP_OK && stored>wall);
    int h,m; assert(lume_time_alarm_info(&h,&m) && h==23 && m==0);
    wall=(time_t)stored; assert(lume_time_tick()==LUME_DUE_ALARM && !stored);
    c.hour=25; assert(lume_time_apply(&c)==ESP_ERR_INVALID_ARG);
    wall=0; assert(!lume_time_valid()); assert(lume_time_apply(&c)==ESP_ERR_INVALID_STATE);
    puts("Hora e alarmes OK"); return 0;
}
