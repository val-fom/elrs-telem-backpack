#include "crsf.h"

#include "bytes.h"
#include "crc8.h"

namespace crsf {

Result parse(const uint8_t* data, size_t len, Frame& out) {
  // Smallest legal frame: sync, len, type, crc.
  if (len < 4) return Result::TooShort;

  const uint8_t frameLen = data[1];  // type + payload + crc
  // Must hold at least type + crc, and must fit in what we were given.
  if (frameLen < 2 || (size_t)frameLen + 2 > len) return Result::BadLength;

  // CRC covers type + payload: from data[2], frameLen - 1 bytes.
  // The CRC byte itself is the last one of the frame: data[frameLen + 1].
  if (crc8_dvb_s2(data + 2, frameLen - 1) != data[frameLen + 1]) {
    return Result::BadCrc;
  }

  out.sync = data[0];
  out.type = data[2];
  out.payload = data + 3;
  out.size = (uint8_t)(frameLen - 2);
  return Result::Ok;
}

Result decodeGps(const Frame& f, Gps& out) {
  if (f.type != TYPE_GPS) return Result::WrongType;
  if (f.size < GPS_PAYLOAD_LEN) return Result::TooShort;

  const uint8_t* p = f.payload;
  out.lat = readBe32s(p) / 1e7;                 // degrees * 10^7
  out.lon = readBe32s(p + 4) / 1e7;             // degrees * 10^7
  out.speedKmh = readBe16(p + 8) / 10.0f;       // km/h * 10
  out.headingDeg = readBe16(p + 10) / 100.0f;   // degrees * 100
  out.altM = (int32_t)readBe16(p + 12) - 1000;  // metres + 1000 offset
  out.sats = p[14];
  return Result::Ok;
}

const char* resultName(Result r) {
  switch (r) {
    case Result::Ok:
      return "ok";
    case Result::TooShort:
      return "too_short";
    case Result::BadLength:
      return "bad_length";
    case Result::BadCrc:
      return "bad_crc";
    case Result::WrongType:
      return "wrong_type";
  }
  return "?";
}

}  // namespace crsf
