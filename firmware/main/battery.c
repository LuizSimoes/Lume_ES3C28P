#include "battery.h"
#include "battery_math.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "sdkconfig.h"

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration;
static const char *TAG="lume_battery";
// Mantido somente em RAM RTC durante a suspensão profunda.
RTC_DATA_ATTR static lume_battery_estimate_t charge;

esp_err_t lume_battery_init(void)
{
#if CONFIG_LUME_VBUS_SENSE_GPIO >= 0 && CONFIG_LUME_CHRG_SENSE_GPIO >= 0
    const int vbus=CONFIG_LUME_VBUS_SENSE_GPIO, chrg=CONFIG_LUME_CHRG_SENSE_GPIO;
    if (vbus==chrg || !GPIO_IS_VALID_GPIO(vbus) || !GPIO_IS_VALID_GPIO(chrg))
        return ESP_ERR_INVALID_ARG;
    gpio_config_t pins={.pin_bit_mask=(1ULL<<vbus)|(1ULL<<chrg),.mode=GPIO_MODE_INPUT};
    if (gpio_config(&pins)!=ESP_OK) return ESP_FAIL;
#endif
    adc_oneshot_unit_init_cfg_t unit={.unit_id=ADC_UNIT_1};
    esp_err_t err=adc_oneshot_new_unit(&unit,&adc);
    adc_oneshot_chan_cfg_t channel={.atten=ADC_ATTEN_DB_12,.bitwidth=ADC_BITWIDTH_DEFAULT};
    if (err==ESP_OK) err=adc_oneshot_config_channel(adc,ADC_CHANNEL_8,&channel); // GPIO9
    adc_cali_curve_fitting_config_t cfg={.unit_id=ADC_UNIT_1,.chan=ADC_CHANNEL_8,
        .atten=ADC_ATTEN_DB_12,.bitwidth=ADC_BITWIDTH_DEFAULT};
    if (err==ESP_OK) err=adc_cali_create_scheme_curve_fitting(&cfg,&calibration);
    if (err!=ESP_OK) ESP_LOGW(TAG,"ADC calibrado indisponivel: %s",esp_err_to_name(err));
    return err;
}
int lume_battery_read_mv(void)
{
    if (!adc || !calibration) return -1;
    int sum=0, n=0;
    for (int i=0;i<16;++i) {
        int raw=0,mv=0;
        if (adc_oneshot_read(adc,ADC_CHANNEL_8,&raw)==ESP_OK &&
            adc_cali_raw_to_voltage(calibration,raw,&mv)==ESP_OK) {
            sum+=mv*2; ++n; // R14 = R15 = 200 kohms
        }
    }
    if (n<12) return -1;
    int mv=sum/n;
    return mv>=2500 && mv<=4500 ? mv : -1;
}
bool lume_battery_update(int mv,unsigned elapsed_seconds)
{
    return lume_battery_estimate_update(&charge,mv,elapsed_seconds);
}
bool lume_battery_pending(void) { return charge.pending; }
void lume_battery_ack(void) { charge.pending=false; }

lume_charge_state_t lume_battery_charge_state(void)
{
#if CONFIG_LUME_VBUS_SENSE_GPIO >= 0 && CONFIG_LUME_CHRG_SENSE_GPIO >= 0
    const gpio_num_t vbus=(gpio_num_t)CONFIG_LUME_VBUS_SENSE_GPIO;
    const gpio_num_t chrg=(gpio_num_t)CONFIG_LUME_CHRG_SENSE_GPIO;
    if (vbus==chrg || !GPIO_IS_VALID_GPIO(vbus) || !GPIO_IS_VALID_GPIO(chrg))
        return LUME_CHARGE_UNKNOWN;
    // Entradas externas já adaptadas para 3,3 V. Não aplicar VBUS diretamente.
    if (!gpio_get_level(vbus)) return LUME_CHARGE_OFF;
    return gpio_get_level(chrg)?LUME_USB_PRESENT:LUME_CHARGE_ACTIVE;
#else
    return LUME_CHARGE_UNKNOWN;
#endif
}
