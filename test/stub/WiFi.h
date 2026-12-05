#pragma once
#include "Arduino.h"
#define WIFI_AP_STA 3
struct IPAddress { String toString() const { return "192.168.4.1"; } };
struct WiFiClass { void mode(int) {} void macAddress(uint8_t *) {} bool softAP(const char *, const char *, int) { return true; } IPAddress softAPIP() { return {}; } };
extern WiFiClass WiFi;
