#include "ap_server.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

#include "geojson.h"

namespace ap {

namespace {

constexpr char SSID[] = "fpv-tracker";
constexpr char PASSWORD[] = "fpv-tracker";  // WPA2 needs at least 8 characters
constexpr uint8_t CHANNEL = 1;              // must match the backpack's channel

WebServer g_server(80);
const track::LastFix* g_fix = nullptr;

void handleRoot() {
  char body[400];
  if (geojson::build(*g_fix, millis(), body, sizeof(body)) == 0) {
    g_server.send(500, "text/plain", "buffer too small");
    return;
  }
  // The position changes every few seconds: never let anyone cache it.
  g_server.sendHeader("Cache-Control", "no-store");
  g_server.send(200, "application/geo+json", body);
}

}  // namespace

void begin(const track::LastFix* fix) {
  g_fix = fix;
  WiFi.softAP(SSID, PASSWORD, CHANNEL);
  WiFi.setTxPower(wifi_power_t::WIFI_POWER_8_5dBm);
  g_server.on("/", handleRoot);
  g_server.begin();
}

void poll() {
  g_server.handleClient();
}

}  // namespace ap
