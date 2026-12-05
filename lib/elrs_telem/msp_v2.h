#pragma once
#include <stddef.h>
#include <stdint.h>

// One MSPv2 frame carried in a single ESP-NOW datagram, as sent by the
// ExpressLRS TX backpack:
//   '$' 'X' '<'|'>' flags func_lo func_hi size_lo size_hi payload... crc
// CRC-8/DVB-S2 covers flags..end of payload.

namespace msp {

constexpr uint16_t ELRS_BACKPACK_CRSF_TLM = 0x0011;  // payload = one CRSF frame
constexpr size_t HEADER_LEN = 8;

enum class ParseResult : uint8_t { Ok, TooShort, BadMagic, BadLength, BadCrc };

struct Frame {
  char direction;  // '<' command or '>' response
  uint8_t flags;
  uint16_t function;
  uint16_t size;
  const uint8_t *payload;  // points into the source buffer
};

ParseResult parse(const uint8_t *data, size_t len, Frame &out);

// Builds a frame into buf (for demo mode and tests). Returns length or 0.
size_t build(uint16_t function, const uint8_t *payload, uint16_t size,
             uint8_t *buf, size_t bufLen, char direction = '<');

const char *resultName(ParseResult r);

}  // namespace msp
