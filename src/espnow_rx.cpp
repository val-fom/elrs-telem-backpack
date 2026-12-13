#include "espnow_rx.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <string.h>

#include "espnow_frame.h"
#include "msp_v2.h"

namespace rx {

namespace {

constexpr uint8_t CHANNEL = 1;  // the backpack's ESP-NOW channel
constexpr size_t SLOTS = 8;
constexpr size_t SLOT_SIZE = 96;  // one MSP frame: 9 bytes + a CRSF frame

struct Slot {
  uint8_t data[SLOT_SIZE];
  size_t len;
};

// A tiny ring buffer. The Wi-Fi task writes (callback), loop() reads, so
// every access is wrapped in a critical section.
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
Slot g_ring[SLOTS];
size_t g_head = 0;  // next slot to write
size_t g_tail = 0;  // next slot to read
uint8_t g_uid[6];
bool g_locked = false;
uint32_t g_seen = 0;
uint32_t g_dropped = 0;

// Runs in the Wi-Fi task for every frame: keep it short, no printing.
void onPacket(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;
  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;

  espnow::Packet p;
  if (espnow::parse(pkt->payload, pkt->rx_ctrl.sig_len, p) !=
      espnow::ParseResult::Ok) {
    return;
  }
  // Only the backpack speaks MSP; this drops other ESP-NOW users.
  msp::Frame f;
  if (msp::parse(p.payload, p.size, f) != msp::ParseResult::Ok) return;
  if (p.size > SLOT_SIZE) return;

  portENTER_CRITICAL(&g_mux);
  if (!g_locked) {
    memcpy(g_uid, p.dest, 6);
    g_locked = true;
  }
  if (memcmp(p.dest, g_uid, 6) == 0) {
    const size_t next = (g_head + 1) % SLOTS;
    if (next == g_tail) {
      ++g_dropped;  // ring full: drop the new frame
    } else {
      memcpy(g_ring[g_head].data, p.payload, p.size);
      g_ring[g_head].len = p.size;
      g_head = next;
      ++g_seen;
    }
  }
  portEXIT_CRITICAL(&g_mux);
}

}  // namespace

bool begin() {
  // AP+STA: ap::begin() adds the access point on the same radio.
  if (!WiFi.mode(WIFI_AP_STA)) return false;
  WiFi.disconnect();

  // Each esp_wifi_* call returns ESP_OK on success. Stop at the first
  // failure: without promiscuous mode on our channel we hear nothing.
  if (esp_wifi_set_promiscuous_rx_cb(&onPacket) != ESP_OK) return false;
  wifi_promiscuous_filter_t filter;
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;  // ESP-NOW = management
  if (esp_wifi_set_promiscuous_filter(&filter) != ESP_OK) return false;
  if (esp_wifi_set_channel(CHANNEL, WIFI_SECOND_CHAN_NONE) != ESP_OK)
    return false;
  return esp_wifi_set_promiscuous(true) == ESP_OK;
}

size_t take(uint8_t* buf, size_t bufLen) {
  size_t n = 0;
  portENTER_CRITICAL(&g_mux);
  if (g_tail != g_head) {
    n = g_ring[g_tail].len;
    if (n <= bufLen)
      memcpy(buf, g_ring[g_tail].data, n);
    else
      n = 0;
    g_tail = (g_tail + 1) % SLOTS;
  }
  portEXIT_CRITICAL(&g_mux);
  return n;
}

bool locked() {
  return g_locked;
}
const uint8_t* uid() {
  return g_uid;
}
uint32_t framesSeen() {
  return g_seen;
}
uint32_t framesDropped() {
  return g_dropped;
}

}  // namespace rx
