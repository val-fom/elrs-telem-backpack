#pragma once
#include <stdint.h>
typedef int esp_err_t;
#define ESP_OK 0
typedef void (*esp_now_recv_cb_t)(const uint8_t *mac, const uint8_t *data, int len);
esp_err_t esp_now_init();
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t);
