#pragma once
#include <stddef.h>
#include <stdint.h>

// One MSPv2 frame, as the ExpressLRS TX backpack sends it in a single
// ESP-NOW datagram:
//
//   byte: 0   1   2        3      4,5       6,7     8..8+size-1  last
//         '$' 'X' '<'|'>'  flags  function  size    payload      crc
//
// function and size are 16-bit little-endian. The CRC (crc8.h) covers
// everything after the direction byte: flags, function, size and payload.

namespace msp {

// The function number the backpack uses to carry one CRSF telemetry frame.
constexpr uint16_t ELRS_BACKPACK_CRSF_TLM = 0x0011;

constexpr size_t HEADER_LEN = 8;  // '$' 'X' dir flags func(2) size(2)
constexpr size_t CRC_LEN = 1;

enum class ParseResult : uint8_t { Ok, TooShort, BadMagic, BadLength, BadCrc };

struct Frame {
  char direction;  // '<' command or '>' response
  uint8_t flags;
  uint16_t function;
  uint16_t size;
  const uint8_t* payload;  // points INTO the buffer given to parse()
};

// Checks and splits one frame. On Ok, `out` describes it.
ParseResult parse(const uint8_t* data, size_t len, Frame& out);

// Writes a frame into buf (for tests and demos). Returns its length,
// or 0 if buf is too small.
size_t build(uint16_t function, const uint8_t* payload, uint16_t size,
             uint8_t* buf, size_t bufLen, char direction = '<');

const char* resultName(ParseResult r);

}  // namespace msp
