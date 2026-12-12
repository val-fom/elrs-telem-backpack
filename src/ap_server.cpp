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
const trail::Trail* g_trail = nullptr;

// geojson::stream() calls this for each piece of the answer.
void sendPiece(void*, const char* text, size_t len) {
  g_server.sendContent(text, len);
}

void handleRoot() {
  // The position changes every few seconds: never let anyone cache it.
  g_server.sendHeader("Cache-Control", "no-store");
  // The length is not known in advance (the trail grows), so the answer goes
  // out in chunks ("Transfer-Encoding: chunked") as stream() produces them.
  g_server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  g_server.send(200, "application/geo+json", "");
  geojson::stream(*g_fix, *g_trail, millis(), &sendPiece, nullptr);
  g_server.sendContent("");  // an empty chunk ends the answer
}

}  // namespace

void begin(const track::LastFix* fix, const trail::Trail* trail) {
  g_fix = fix;
  g_trail = trail;
  WiFi.softAP(SSID, PASSWORD, CHANNEL);
  WiFi.setTxPower(wifi_power_t::WIFI_POWER_8_5dBm);
  g_server.on("/", handleRoot);
  g_server.begin();
}

void poll() {
  g_server.handleClient();
}

}  // namespace ap
