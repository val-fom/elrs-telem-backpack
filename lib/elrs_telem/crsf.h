#pragma once
#include <stddef.h>
#include <stdint.h>

// CRSF telemetry frame, the "letter" that lives inside the MSP "envelope":
//
//   [sync][len][type][payload ... ][crc]
//
// len   = number of bytes after it: type + payload + crc
// crc   = CRC-8/DVB-S2 over type + payload (same function as MSP)
// All multi-byte numbers inside a CRSF payload are BIG-endian.

namespace crsf {

constexpr uint8_t TYPE_GPS = 0x02;
constexpr size_t GPS_PAYLOAD_LEN = 15;

enum class ParseResult : uint8_t { Ok, TooShort, BadLength, BadCrc, WrongType };

// A validated frame. payload points INTO the buffer you passed to parse().
struct Frame {
  uint8_t sync;
  uint8_t type;
  const uint8_t* payload;
  uint8_t size;  // payload length in bytes
};

struct Gps {
  double lat;        // degrees, + north
  double lon;        // degrees, + east
  float speedKmh;    // ground speed
  float headingDeg;  // course over ground
  int32_t altM;      // metres above sea level
  uint8_t sats;
};

// Checks length and CRC, fills `out`. Does not look at the payload.
ParseResult parse(const uint8_t* data, size_t len, Frame& out);

// Reads a GPS payload (type 0x02) from an already parsed frame.
ParseResult decodeGps(const Frame& f, Gps& out);

const char* resultName(ParseResult r);

}  // namespace crsf
