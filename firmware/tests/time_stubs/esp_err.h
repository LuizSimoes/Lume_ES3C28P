#pragma once
typedef int esp_err_t;
enum { ESP_OK=0, ESP_ERR_INVALID_ARG=1, ESP_ERR_INVALID_STATE=2, ESP_FAIL=3 };
const char *esp_err_to_name(esp_err_t e);
