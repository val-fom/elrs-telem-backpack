#include "espnow_frame.h"

#include <string.h>

namespace espnow {

namespace {
constexpr uint8_t ACTION_FRAME_CONTROL = 0xD0;
constexpr uint8_t CATEGORY_VENDOR = 0x7F;
constexpr uint8_t ELEMENT_VENDOR = 0xDD;
constexpr uint8_t TYPE_ESPNOW = 0x04;
constexpr uint8_t OUI[3] = {0x18, 0xFE, 0x34};  // Espressif
}  // namespace

ParseResult parse(const uint8_t* frame, size_t len, Packet& out) {
  if (len < PAYLOAD_OFFSET) return ParseResult::TooShort;

  if (frame[0] != ACTION_FRAME_CONTROL || frame[24] != CATEGORY_VENDOR ||
      memcmp(frame + 25, OUI, 3) != 0 || frame[32] != ELEMENT_VENDOR ||
      memcmp(frame + 34, OUI, 3) != 0 || frame[37] != TYPE_ESPNOW) {
    return ParseResult::NotEspNow;
  }

  // Element length = OUI(3) + type(1) + version(1) + payload. Trust it,
  // not the buffer length: the radio appends a 4-byte checksum after it.
  const size_t elementLen = frame[33];
  if (elementLen < 5) return ParseResult::BadLength;
  const size_t payloadLen = elementLen - 5;
  if (PAYLOAD_OFFSET + payloadLen > len) return ParseResult::BadLength;

  memcpy(out.dest, frame + 4, 6);
  memcpy(out.src, frame + 10, 6);
  out.payload = frame + PAYLOAD_OFFSET;
  out.size = payloadLen;
  return ParseResult::Ok;
}

const char* resultName(ParseResult r) {
  switch (r) {
    case ParseResult::Ok:
      return "ok";
    case ParseResult::TooShort:
      return "too_short";
    case ParseResult::NotEspNow:
      return "not_espnow";
    case ParseResult::BadLength:
      return "bad_length";
  }
  return "?";
}

}  // namespace espnow
