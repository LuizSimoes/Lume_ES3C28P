#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

esp_err_t lume_settings_init(void);
bool lume_settings_muted(void);
int lume_settings_volume(void);
int lume_settings_touch_map(void);
esp_err_t lume_settings_set_mute(bool muted);
esp_err_t lume_settings_set_volume(int volume);
esp_err_t lume_settings_set_touch_map(int map);
bool lume_settings_wifi(char ssid[33],char password[65]);
esp_err_t lume_settings_set_wifi(const char *ssid,const char *password);
esp_err_t lume_settings_set_key(const char *key);
bool lume_settings_key(char *key,size_t capacity);
esp_err_t lume_settings_set_config(const char *ssid,const char *password,const char *key);

#include <stdint.h>
int64_t lume_settings_alarm_get(void);
esp_err_t lume_settings_alarm_set(int64_t epoch);
esp_err_t lume_settings_words_get(void *data,size_t *size);
esp_err_t lume_settings_words_set(const void *data,size_t size);
