// Host tests for espnow_frame.h / espnow_frame.cpp. Run: make -C test/host
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "espnow_frame.h"

using espnow::ParseResult;

// Builds an ESP-NOW action frame around `payload`, the way the radio would
// hand it to us, including a 4-byte trailing checksum.
static size_t makeFrame(const uint8_t dest[6], const uint8_t src[6],
                        const uint8_t* payload, size_t size, uint8_t* buf) {
  memset(buf, 0, 39);
  buf[0] = 0xD0;
  memcpy(buf + 4, dest, 6);
  memcpy(buf + 10, src, 6);
  buf[24] = 0x7F;
  const uint8_t oui[3] = {0x18, 0xFE, 0x34};
  memcpy(buf + 25, oui, 3);
  buf[28] = 0x11;  // "random" bytes
  buf[32] = 0xDD;
  buf[33] = (uint8_t)(5 + size);
  memcpy(buf + 34, oui, 3);
  buf[37] = 0x04;
  buf[38] = 0x01;
  memcpy(buf + 39, payload, size);
  memset(buf + 39 + size, 0xEE, 4);  // trailing FCS
  return 39 + size + 4;
}

int main() {
  const uint8_t dest[6] = {0x6A, 0x13, 0x12, 0xCE, 0xC1, 0x1E};
  const uint8_t src[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  const uint8_t payload[] = {0x24, 0x58, 0x3C, 0x00, 0x11,
                             0x00, 0x00, 0x00, 0x99};

  uint8_t frame[128];
  const size_t n = makeFrame(dest, src, payload, sizeof(payload), frame);

  espnow::Packet p;
  CHECK(espnow::parse(frame, n, p) == ParseResult::Ok);
  CHECK(memcmp(p.dest, dest, 6) == 0);
  CHECK(memcmp(p.src, src, 6) == 0);
  CHECK(p.size == sizeof(payload));  // the trailing checksum is not included
  CHECK(memcmp(p.payload, payload, sizeof(payload)) == 0);

  // Too short to hold even the headers.
  CHECK(espnow::parse(frame, 38, p) == ParseResult::TooShort);

  // Other 802.11 frames (beacons etc.) are rejected, not misread.
  uint8_t bad[128];
  memcpy(bad, frame, n);
  bad[0] = 0x80;  // beacon
  CHECK(espnow::parse(bad, n, p) == ParseResult::NotEspNow);

  memcpy(bad, frame, n);
  bad[26] ^= 0x01;  // wrong OUI
  CHECK(espnow::parse(bad, n, p) == ParseResult::NotEspNow);

  memcpy(bad, frame, n);
  bad[37] = 0x05;  // not the ESP-NOW element type
  CHECK(espnow::parse(bad, n, p) == ParseResult::NotEspNow);

  // Element length that points past the end of the buffer.
  memcpy(bad, frame, n);
  bad[33] = 200;
  CHECK(espnow::parse(bad, n, p) == ParseResult::BadLength);
  memcpy(bad, frame, n);
  bad[33] = 3;  // smaller than OUI + type + version
  CHECK(espnow::parse(bad, n, p) == ParseResult::BadLength);

  CHECK(strcmp(espnow::resultName(ParseResult::NotEspNow), "not_espnow") == 0);
  return finish();
}
