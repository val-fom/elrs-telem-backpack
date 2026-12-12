// Firmware entry point: listen to the backpack, keep the last good GPS fix,
// serve it over Wi-Fi, and print what happens on USB serial.

#include <Arduino.h>
#include <WiFi.h>
#include <stdint.h>

#include "ap_server.h"
#include "crsf.h"
#include "espnow_rx.h"
#include "msp_v2.h"
#include "track.h"
#include "trail.h"

// The ESP32-C3 SuperMini has a blue LED on GPIO8. It is wired "active low":
// writing LOW turns it on, HIGH turns it off.
constexpr int LED_PIN = 8;
constexpr bool LED_ACTIVE_LOW = true;

static void setLed(bool on) {
  digitalWrite(LED_PIN, (on != LED_ACTIVE_LOW) ? HIGH : LOW);
}

// The last position we trust. The web server reads it to serve the map.
static track::LastFix g_lastFix;

// Every kept point (3 m apart or more), for the yellow line on the map.
static trail::Trail g_trail;

// One live frame from the air: MSP envelope -> CRSF -> GPS.
static void handleLive(const uint8_t* data, size_t len) {
  msp::Frame f;
  if (msp::parse(data, len, f) != msp::ParseResult::Ok) return;
  if (f.function != msp::ELRS_BACKPACK_CRSF_TLM) return;

  crsf::Frame c;
  if (crsf::parse(f.payload, f.size, c) != crsf::ParseResult::Ok) return;
  if (c.type != crsf::TYPE_GPS) return;  // battery, attitude... ignored for now

  crsf::Gps g;
  if (crsf::decodeGps(c, g) != crsf::ParseResult::Ok) return;
  const bool kept = track::update(g_lastFix, g, millis());
  if (kept) g_trail.add(g.lat, g.lon);
  Serial.printf(
      "LIVE GPS: lat %.7f lon %.7f, %.1f km/h, hdg %.1f, alt %ld m, "
      "%u sats [%s]\n",
      g.lat, g.lon, g.speedKmh, g.headingDeg, (long)g.altM, (unsigned)g.sats,
      kept ? "kept" : "ignored");
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  Serial.begin(115200);
  delay(1500);  // native USB needs a moment before the monitor can see output

  Serial.println();
  Serial.println("elrs-telem-backpack: hello");
  Serial.printf("Chip: %s rev %d, %d core(s), %lu MHz\n", ESP.getChipModel(),
                ESP.getChipRevision(), ESP.getChipCores(),
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %lu KB, free heap: %lu bytes\n",
                (unsigned long)(ESP.getFlashChipSize() / 1024),
                (unsigned long)ESP.getFreeHeap());

  rx::begin();
  ap::begin(&g_lastFix, &g_trail);
  Serial.printf("Wi-Fi AP up, GeoJSON at http://%s/\n",
                WiFi.softAPIP().toString().c_str());
  Serial.println("Listening for the backpack on channel 1...");
}

void loop() {
  static uint32_t lastBlinkMs = 0, lastPrintMs = 0;
  static bool ledOn = false;
  const uint32_t now = millis();

  // Non-blocking blink: check the clock instead of calling delay(),
  // so the loop stays free for other work in later steps.
  if (now - lastBlinkMs >= 500) {
    lastBlinkMs = now;
    ledOn = !ledOn;
    setLed(ledOn);
  }

  uint8_t buf[96];
  while (const size_t n = rx::take(buf, sizeof(buf))) handleLive(buf, n);

  ap::poll();

  if (now - lastPrintMs >= 2000) {
    lastPrintMs = now;
    Serial.printf("alive, uptime %lu s, frames %lu, dropped %lu",
                  (unsigned long)(now / 1000), (unsigned long)rx::framesSeen(),
                  (unsigned long)rx::framesDropped());
    if (rx::locked()) {
      const uint8_t* u = rx::uid();
      Serial.printf(", backpack %02X:%02X:%02X:%02X:%02X:%02X", u[0], u[1],
                    u[2], u[3], u[4], u[5]);
    }
    Serial.println();
  }
}
