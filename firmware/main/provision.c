#include "provision.h"
#include "settings.h"
#include <string.h>
#include "cJSON.h"
#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG="lume_usb";
static void clear_secret(void *p,size_t n) { volatile unsigned char *v=p; while (n--) *v++=0; }
static void ack(const char *s)
{
    usb_serial_jtag_write_bytes(s,strlen(s),pdMS_TO_TICKS(500));
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(500));
}
static bool valid(const char *s,size_t max) {
    if (!s || !s[0] || strlen(s)>max) return false;
    for (;*s;++s) if ((unsigned char)*s<32 || *s==127) return false;
    return true;
}
static void process(char *line)
{
    const char prefix[]="LUMESET1 ";
    if (strncmp(line,prefix,sizeof(prefix)-1)) return;
    cJSON *j=cJSON_Parse(line+sizeof(prefix)-1);
    cJSON *s=cJSON_GetObjectItemCaseSensitive(j,"ssid");
    cJSON *p=cJSON_GetObjectItemCaseSensitive(j,"password");
    cJSON *k=cJSON_GetObjectItemCaseSensitive(j,"key");
    if (!cJSON_IsString(s) || !cJSON_IsString(p) || !cJSON_IsString(k) ||
        !valid(s->valuestring,32) || strlen(p->valuestring)>63 ||
        (p->valuestring[0] && !valid(p->valuestring,63)) ||
        !valid(k->valuestring,255)) {
        ack("\nLUME_CONFIG_INVALID\n");
    } else {
        esp_err_t e=lume_settings_set_config(s->valuestring,p->valuestring,k->valuestring);
        if (e==ESP_OK) {
            ack("\nLUME_CONFIG_OK\n");
            vTaskDelay(pdMS_TO_TICKS(700));
            esp_restart();
        } else ack("\nLUME_CONFIG_ERROR\n");
    }
    if (p && cJSON_IsString(p)) clear_secret(p->valuestring,strlen(p->valuestring));
    if (k && cJSON_IsString(k)) clear_secret(k->valuestring,strlen(k->valuestring));
    cJSON_Delete(j);
}
static void task(void *unused)
{
    (void)unused;
    static char line[1024]; size_t used=0; bool overflow=false;
    for (;;) {
        char c;
        int n=usb_serial_jtag_read_bytes(&c,1,pdMS_TO_TICKS(100));
        if (n!=1) continue;
        if (c=='\n') {
            if (!overflow) { line[used]=0; process(line); }
            clear_secret(line,sizeof(line)); used=0; overflow=false;
        } else if (c!='\r' && !overflow) {
            if (used<sizeof(line)-1) line[used++]=c;
            else overflow=true;
        }
    }
}
esp_err_t lume_provision_init(void)
{
    if (!usb_serial_jtag_is_driver_installed()) {
        usb_serial_jtag_driver_config_t cfg=USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
        cfg.rx_buffer_size=2048;
        esp_err_t e=usb_serial_jtag_driver_install(&cfg);
        if (e!=ESP_OK) return e;
    }
    if (xTaskCreate(task,"lume_usb",4096,NULL,4,NULL)!=pdPASS) return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG,"Configuracao USB pronta");
    return ESP_OK;
}
