// Step 1: prove the toolchain works end to end.
// Build -> flash -> the LED blinks and the board says hello on USB serial.

#include <Arduino.h>
#include <WiFi.h>
#include <stdint.h>
#include <string.h>

#include "ap_server.h"
#include "crsf.h"
#include "espnow_rx.h"
#include "msp_v2.h"
#include "track.h"

// The ESP32-C3 SuperMini has a blue LED on GPIO8. It is wired "active low":
// writing LOW turns it on, HIGH turns it off.
constexpr int LED_PIN = 8;
constexpr bool LED_ACTIVE_LOW = true;

static void setLed(bool on) {
  digitalWrite(LED_PIN, (on != LED_ACTIVE_LOW) ? HIGH : LOW);
}

// Step 2: a frame exactly as the ELRS backpack would send it. The payload
// (from byte 8) is a CRSF GPS frame; we only unwrap the MSP envelope here.
static const uint8_t SAMPLE_MSP[] = {0x24, 0x58, 0x3C, 0x00, 0x11, 0x00, 0x13,
                                     0x00, 0xC8, 0x11, 0x02, 0x1E, 0x12, 0x13,
                                     0xF2, 0x12, 0x31, 0x80, 0x50, 0x01, 0xC2,
                                     0x23, 0x28, 0x04, 0x60, 0x09, 0x8C, 0x33};

static void printMsp(const uint8_t* data, size_t len) {
  msp::Frame f;
  const msp::ParseResult r = msp::parse(data, len, f);
  if (r != msp::ParseResult::Ok) {
    Serial.printf("MSP: %s\n", msp::resultName(r));
    return;
  }
  Serial.printf("MSP: ok, function 0x%04X, payload %u bytes:", f.function,
                (unsigned)f.size);
  for (uint16_t i = 0; i < f.size; ++i) Serial.printf(" %02X", f.payload[i]);
  Serial.println();

  // Open the "letter" inside the "envelope": a CRSF frame.
  if (f.function != msp::ELRS_BACKPACK_CRSF_TLM) return;
  crsf::Frame c;
  crsf::Gps g;
  crsf::ParseResult cr = crsf::parse(f.payload, f.size, c);
  if (cr == crsf::ParseResult::Ok) cr = crsf::decodeGps(c, g);
  if (cr != crsf::ParseResult::Ok) {
    Serial.printf("CRSF: %s\n", crsf::resultName(cr));
    return;
  }
  Serial.printf(
      "CRSF GPS: lat %.7f lon %.7f, %.1f km/h, hdg %.1f, alt %ld m, "
      "%u sats\n",
      g.lat, g.lon, g.speedKmh, g.headingDeg, (long)g.altM, (unsigned)g.sats);
}

// The last position we trust. Later steps read it to serve the map.
static track::LastFix g_lastFix;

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

  // Factory MAC address burned into the chip (eFuse). Later steps will
  // replace the Wi-Fi MAC with one derived from the ELRS bind phrase.
  const uint64_t mac = ESP.getEfuseMac();
  Serial.printf("Factory MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                (unsigned)(mac & 0xFF), (unsigned)((mac >> 8) & 0xFF),
                (unsigned)((mac >> 16) & 0xFF), (unsigned)((mac >> 24) & 0xFF),
                (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));

  // Good frame, then the same frame with one bit flipped.
  printMsp(SAMPLE_MSP, sizeof(SAMPLE_MSP));
  uint8_t damaged[sizeof(SAMPLE_MSP)];
  memcpy(damaged, SAMPLE_MSP, sizeof(damaged));
  damaged[12] ^= 0x01;
  printMsp(damaged, sizeof(damaged));

  rx::begin();
  ap::begin(&g_lastFix);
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
