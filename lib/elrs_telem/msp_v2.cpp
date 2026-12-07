#include "msp_v2.h"

#include <string.h>

#include "bytes.h"
#include "crc8.h"

namespace msp {

ParseResult parse(const uint8_t* data, size_t len, Frame& out) {
  // Smallest possible frame: header + empty payload + crc.
  if (len < HEADER_LEN + CRC_LEN) return ParseResult::TooShort;

  if (data[0] != '$' || data[1] != 'X' || (data[2] != '<' && data[2] != '>')) {
    return ParseResult::BadMagic;
  }

  const uint16_t size = readLe16(data + 6);
  // The size field is untrusted: check it fits before touching the payload.
  if (HEADER_LEN + size + CRC_LEN > len) return ParseResult::BadLength;

  // CRC covers flags(1) + function(2) + size(2) + payload.
  const uint8_t crc = crc8_dvb_s2(data + 3, 5 + size);
  if (crc != data[HEADER_LEN + size]) return ParseResult::BadCrc;

  out.direction = (char)data[2];
  out.flags = data[3];
  out.function = readLe16(data + 4);
  out.size = size;
  out.payload = data + HEADER_LEN;
  return ParseResult::Ok;
}

size_t build(uint16_t function, const uint8_t* payload, uint16_t size,
             uint8_t* buf, size_t bufLen, char direction) {
  const size_t total = HEADER_LEN + size + CRC_LEN;
  if (total > bufLen) return 0;

  buf[0] = '$';
  buf[1] = 'X';
  buf[2] = (uint8_t)direction;
  buf[3] = 0;  // flags
  buf[4] = (uint8_t)(function & 0xFF);
  buf[5] = (uint8_t)(function >> 8);
  buf[6] = (uint8_t)(size & 0xFF);
  buf[7] = (uint8_t)(size >> 8);
  if (size) memcpy(buf + HEADER_LEN, payload, size);
  buf[HEADER_LEN + size] = crc8_dvb_s2(buf + 3, 5 + size);
  return total;
}

const char* resultName(ParseResult r) {
  switch (r) {
    case ParseResult::Ok:
      return "ok";
    case ParseResult::TooShort:
      return "too_short";
    case ParseResult::BadMagic:
      return "bad_magic";
    case ParseResult::BadLength:
      return "bad_length";
    case ParseResult::BadCrc:
      return "bad_crc";
  }
  return "?";
}

}  // namespace msp
