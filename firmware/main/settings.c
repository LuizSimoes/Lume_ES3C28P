#include "settings.h"
#include <string.h>
#include "nvs.h"
#include "nvs_flash.h"

static nvs_handle_t handle;
static bool ready, muted=false;
static int volume=2, touch_map=-1;
esp_err_t lume_settings_init(void)
{
    esp_err_t err=nvs_flash_init();
    if (err==ESP_OK) err=nvs_open("lume",NVS_READWRITE,&handle);
    if (err!=ESP_OK) return err; // Não apagar dados automaticamente.
    ready=true;
    uint8_t m=0,v=2; int32_t t=-1;
    if (nvs_get_u8(handle,"muted",&m)==ESP_OK) muted=m!=0;
    if (nvs_get_u8(handle,"volume",&v)==ESP_OK && v<=2) volume=v;
    if (nvs_get_i32(handle,"touchmap",&t)==ESP_OK && t>=0 && t<8) touch_map=t;
    return ESP_OK;
}
bool lume_settings_muted(void) { return muted; }
int lume_settings_volume(void) { return volume; }
int lume_settings_touch_map(void) { return touch_map; }
esp_err_t lume_settings_set_mute(bool v)
{
    if (!ready) return ESP_ERR_INVALID_STATE;
    esp_err_t e=nvs_set_u8(handle,"muted",v?1:0);
    if (e==ESP_OK) e=nvs_commit(handle);
    if (e==ESP_OK) muted=v;
    return e;
}
esp_err_t lume_settings_set_volume(int v)
{
    if (!ready || v<0 || v>2) return ESP_ERR_INVALID_ARG;
    esp_err_t e=nvs_set_u8(handle,"volume",v);
    if (e==ESP_OK) e=nvs_commit(handle);
    if (e==ESP_OK) volume=v;
    return e;
}
esp_err_t lume_settings_set_touch_map(int v)
{
    if (!ready || v<0 || v>7) return ESP_ERR_INVALID_ARG;
    esp_err_t e=nvs_set_i32(handle,"touchmap",v);
    if (e==ESP_OK) e=nvs_commit(handle);
    if (e==ESP_OK) touch_map=v;
    return e;
}
bool lume_settings_wifi(char ssid[33],char password[65])
{
    if (!ready) return false;
    size_t a=33,b=65;
    return nvs_get_str(handle,"ssid",ssid,&a)==ESP_OK && ssid[0] &&
           nvs_get_str(handle,"wifi_pass",password,&b)==ESP_OK;
}
esp_err_t lume_settings_set_wifi(const char *ssid,const char *password)
{
    if (!ready || !ssid || !password || !ssid[0] || strlen(ssid)>32 ||
        strlen(password)>63 || (password[0] && strlen(password)<8)) return ESP_ERR_INVALID_ARG;
    esp_err_t e=nvs_set_str(handle,"ssid",ssid);
    if (e==ESP_OK) e=nvs_set_str(handle,"wifi_pass",password);
    if (e==ESP_OK) e=nvs_commit(handle);
    return e;
}
esp_err_t lume_settings_set_key(const char *key)
{
    if (!ready || !key || !key[0] || strlen(key)>255) return ESP_ERR_INVALID_ARG;
    esp_err_t e=nvs_set_str(handle,"api_key",key);
    return e==ESP_OK?nvs_commit(handle):e;
}

bool lume_settings_key(char *key,size_t capacity)
{
    if (!ready || !key || !capacity) return false;
    size_t n=capacity;
    return nvs_get_str(handle,"api_key",key,&n)==ESP_OK && key[0];
}

esp_err_t lume_settings_set_config(const char *ssid,const char *password,const char *key)
{
    if (!ready || !ssid || !password || !key || !ssid[0] || !key[0] ||
        strlen(ssid)>32 || strlen(password)>63 || strlen(key)>255 ||
        (password[0] && strlen(password)<8)) return ESP_ERR_INVALID_ARG;
    esp_err_t e=nvs_set_str(handle,"ssid",ssid);
    if (e==ESP_OK) e=nvs_set_str(handle,"wifi_pass",password);
    if (e==ESP_OK) e=nvs_set_str(handle,"api_key",key);
    return e==ESP_OK?nvs_commit(handle):e;
}

int64_t lume_settings_alarm_get(void)
{
    int64_t v=0;
    if (ready) nvs_get_i64(handle,"alarm_epoch",&v);
    return v>0?v:0;
}
esp_err_t lume_settings_alarm_set(int64_t v)
{
    if (!ready || v<0) return ESP_ERR_INVALID_STATE;
    esp_err_t e=nvs_set_i64(handle,"alarm_epoch",v);
    return e==ESP_OK?nvs_commit(handle):e;
}
esp_err_t lume_settings_words_get(void *data,size_t *size)
{
    return ready?nvs_get_blob(handle,"local_words",data,size):ESP_ERR_INVALID_STATE;
}
esp_err_t lume_settings_words_set(const void *data,size_t size)
{
    if (!ready) return ESP_ERR_INVALID_STATE;
    esp_err_t e=nvs_set_blob(handle,"local_words",data,size);
    return e==ESP_OK?nvs_commit(handle):e;
}
