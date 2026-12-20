#include "sleep.h"
#include "time_service.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void lume_sleep_release_pins(void)
{
    gpio_hold_dis(GPIO_NUM_45);
    gpio_hold_dis(GPIO_NUM_1);
    gpio_deep_sleep_hold_dis();
    rtc_gpio_deinit(GPIO_NUM_17);
}
esp_err_t lume_sleep_enter(void)
{
    // A interrupção do touch precisa estar em nível alto antes de dormir.
    gpio_set_direction(GPIO_NUM_17,GPIO_MODE_INPUT);
    gpio_set_pull_mode(GPIO_NUM_17,GPIO_PULLUP_ONLY);
    for (int i=0;i<40 && gpio_get_level(GPIO_NUM_17)==0;++i) vTaskDelay(pdMS_TO_TICKS(50));
    if (gpio_get_level(GPIO_NUM_17)==0) return ESP_ERR_INVALID_STATE;
    esp_err_t e=rtc_gpio_init(GPIO_NUM_17);
    if (e==ESP_OK) e=rtc_gpio_set_direction(GPIO_NUM_17,RTC_GPIO_MODE_INPUT_ONLY);
    if (e==ESP_OK) e=rtc_gpio_pullup_en(GPIO_NUM_17);
    if (e==ESP_OK) e=rtc_gpio_pulldown_dis(GPIO_NUM_17);
    if (e==ESP_OK) e=esp_sleep_enable_ext1_wakeup_io(1ULL<<17,ESP_EXT1_WAKEUP_ANY_LOW);
    if (e==ESP_OK) e=esp_sleep_enable_timer_wakeup(lume_time_sleep_us());
    if (e!=ESP_OK) { rtc_gpio_deinit(GPIO_NUM_17); return e; }
    gpio_set_level(GPIO_NUM_45,0);
    gpio_set_level(GPIO_NUM_1,1);
    gpio_hold_en(GPIO_NUM_45); gpio_hold_en(GPIO_NUM_1);
    gpio_deep_sleep_hold_en();
    lume_time_sleep_prepare();
    esp_deep_sleep_start();
    return ESP_FAIL;
}
