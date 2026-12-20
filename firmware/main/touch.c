#include "touch.h"
#include <stdlib.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

esp_err_t lume_touch_init(void)
{
    const i2c_config_t bus={.mode=I2C_MODE_MASTER,.sda_io_num=GPIO_NUM_16,
        .scl_io_num=GPIO_NUM_15,.master.clk_speed=100000};
    esp_err_t e=i2c_param_config(I2C_NUM_0,&bus);
    if (e==ESP_OK) e=i2c_driver_install(I2C_NUM_0,I2C_MODE_MASTER,0,0,0);
    if (e!=ESP_OK) return e;
    gpio_config_t reset={.pin_bit_mask=1ULL<<GPIO_NUM_18,.mode=GPIO_MODE_OUTPUT};
    e=gpio_config(&reset);
    if (e!=ESP_OK) return e;
    gpio_set_level(GPIO_NUM_18,0); vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(GPIO_NUM_18,1); vTaskDelay(pdMS_TO_TICKS(200));
    return ESP_OK;
}
esp_err_t lume_touch_read(bool *pressed,lume_point_t *raw)
{
    uint8_t reg=0x02,data[5]={0};
    if (!pressed || !raw) return ESP_ERR_INVALID_ARG;
    esp_err_t e=i2c_master_write_read_device(I2C_NUM_0,0x38,&reg,1,data,5,pdMS_TO_TICKS(50));
    if (e!=ESP_OK) return e;
    *pressed=(data[0]&15)>0;
    if (*pressed) { raw->x=((data[1]&15)<<8)|data[2]; raw->y=((data[3]&15)<<8)|data[4]; }
    return ESP_OK;
}
lume_point_t lume_touch_map(lume_point_t p,int map)
{
    int x=(map&1)?p.y:p.x, y=(map&1)?p.x:p.y;
    if (map&2) x=239-x;
    if (map&4) y=319-y;
    return (lume_point_t){x,y};
}
int lume_touch_fit(const lume_point_t raw[3],const lume_point_t target[3])
{
    int best=-1; int64_t best_error=INT64_MAX;
    for (int map=0;map<8;++map) {
        int64_t error=0; bool valid=true;
        for (int i=0;i<3;++i) {
            lume_point_t p=lume_touch_map(raw[i],map);
            if (p.x < -15 || p.x>254 || p.y < -15 || p.y>334) valid=false;
            int dx=p.x-target[i].x,dy=p.y-target[i].y;
            error+=(int64_t)dx*dx+(int64_t)dy*dy;
        }
        if (valid && error<best_error) { best_error=error; best=map; }
    }
    return best_error<=3*60*60?best:-1;
}
