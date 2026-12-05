#pragma once
#include "esp_now.h"
#define WIFI_IF_STA 0
#define WIFI_PS_NONE 0
esp_err_t esp_wifi_set_mac(int, const uint8_t *);
esp_err_t esp_wifi_set_ps(int);
