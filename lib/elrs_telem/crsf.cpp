#include "crsf.h"

#include "bytes.h"
#include "crc8.h"

namespace crsf {

ParseResult parse(const uint8_t* data, size_t len, Frame& out) {
  // Smallest legal frame: sync, len, type, crc.
  if (len < 4) return ParseResult::TooShort;

  const uint8_t frameLen = data[1];  // type + payload + crc
  // Must hold at least type + crc, and must fit in what we were given.
  if (frameLen < 2 || (size_t)frameLen + 2 > len) return ParseResult::BadLength;

  // CRC covers type + payload: from data[2], frameLen - 1 bytes.
  // The CRC byte itself is the last one of the frame: data[frameLen + 1].
  if (crc8_dvb_s2(data + 2, frameLen - 1) != data[frameLen + 1]) {
    return ParseResult::BadCrc;
  }

  out.sync = data[0];
  out.type = data[2];
  out.payload = data + 3;
  out.size = (uint8_t)(frameLen - 2);
  return ParseResult::Ok;
}

ParseResult decodeGps(const Frame& f, Gps& out) {
  if (f.type != TYPE_GPS) return ParseResult::WrongType;
  if (f.size < GPS_PAYLOAD_LEN) return ParseResult::TooShort;

  const uint8_t* p = f.payload;
  out.lat = readBe32s(p) / 1e7;                 // degrees * 10^7
  out.lon = readBe32s(p + 4) / 1e7;             // degrees * 10^7
  out.speedKmh = readBe16(p + 8) / 10.0f;       // km/h * 10
  out.headingDeg = readBe16(p + 10) / 100.0f;   // degrees * 100
  out.altM = (int32_t)readBe16(p + 12) - 1000;  // metres + 1000 offset
  out.sats = p[14];
  return ParseResult::Ok;
}

const char* resultName(ParseResult r) {
  switch (r) {
    case ParseResult::Ok:
      return "ok";
    case ParseResult::TooShort:
      return "too_short";
    case ParseResult::BadLength:
      return "bad_length";
    case ParseResult::BadCrc:
      return "bad_crc";
    case ParseResult::WrongType:
      return "wrong_type";
  }
  return "?";
}

}  // namespace crsf
