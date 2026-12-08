// Host tests for crsf.h / crsf.cpp. Run: make -C test/host
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "crsf.h"

using crsf::ParseResult;

int main() {
  // The CRSF frame carried inside the MSP sample (see test_msp.cpp):
  // sync C8, len 0x11, type 02 (GPS), 15 payload bytes, crc 8C.
  const uint8_t sample[] = {0xC8, 0x11, 0x02, 0x1E, 0x12, 0x13, 0xF2,
                            0x12, 0x31, 0x80, 0x50, 0x01, 0xC2, 0x23,
                            0x28, 0x04, 0x60, 0x09, 0x8C};

  crsf::Frame f;
  CHECK(crsf::parse(sample, sizeof(sample), f) == ParseResult::Ok);
  CHECK(f.sync == 0xC8);
  CHECK(f.type == crsf::TYPE_GPS);
  CHECK(f.size == 15);
  CHECK(f.payload == sample + 3);

  crsf::Gps g;
  CHECK(crsf::decodeGps(f, g) == ParseResult::Ok);
  CHECK_NEAR(g.lat, 50.4501234, 1e-9);
  CHECK_NEAR(g.lon, 30.5234000, 1e-9);
  CHECK_NEAR(g.speedKmh, 45.0, 1e-4);
  CHECK_NEAR(g.headingDeg, 90.0, 1e-4);
  CHECK(g.altM == 120);
  CHECK(g.sats == 9);

  // Errors from parse().
  CHECK(crsf::parse(sample, 3, f) == ParseResult::TooShort);

  uint8_t bad[sizeof(sample)];

  memcpy(bad, sample, sizeof(sample));
  bad[1] = 0x01;  // len smaller than type + crc
  CHECK(crsf::parse(bad, sizeof(bad), f) == ParseResult::BadLength);

  memcpy(bad, sample, sizeof(sample));
  bad[1] = 0x40;  // len claims more bytes than we have
  CHECK(crsf::parse(bad, sizeof(bad), f) == ParseResult::BadLength);

  memcpy(bad, sample, sizeof(sample));
  bad[10] ^= 0x01;  // one flipped bit in the payload
  CHECK(crsf::parse(bad, sizeof(bad), f) == ParseResult::BadCrc);

  // decodeGps() refuses a frame of another type or with a short payload.
  crsf::Frame other = {0xC8, 0x08, sample + 3, 15};
  CHECK(crsf::decodeGps(other, g) == ParseResult::WrongType);
  crsf::Frame shortGps = {0xC8, crsf::TYPE_GPS, sample + 3, 14};
  CHECK(crsf::decodeGps(shortGps, g) == ParseResult::TooShort);

  // South / west: negative degrees come out negative.
  const uint8_t south[] = {0xEB, 0xDA, 0x87, 0x80};  // -33.8 deg
  uint8_t payload[15] = {};
  memcpy(payload, south, 4);
  memcpy(payload + 4, south, 4);
  crsf::Frame sw = {0xC8, crsf::TYPE_GPS, payload, 15};
  CHECK(crsf::decodeGps(sw, g) == ParseResult::Ok);
  CHECK_NEAR(g.lat, -33.8, 1e-9);
  CHECK_NEAR(g.lon, -33.8, 1e-9);

  CHECK(strcmp(crsf::resultName(ParseResult::BadCrc), "bad_crc") == 0);
  return finish();
}
