// Host tests for msp_v2.h / msp_v2.cpp. Run: make -C test/host
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "msp_v2.h"

using msp::ParseResult;

int main() {
  // A real frame as the backpack would send it: function 0x0011 carrying
  // a 19-byte CRSF GPS frame. The CRC byte (0x33) was computed separately
  // with an independent Python script, not with our own code.
  const uint8_t sample[] = {0x24, 0x58, 0x3C, 0x00, 0x11, 0x00, 0x13,
                            0x00, 0xC8, 0x11, 0x02, 0x1E, 0x12, 0x13,
                            0xF2, 0x12, 0x31, 0x80, 0x50, 0x01, 0xC2,
                            0x23, 0x28, 0x04, 0x60, 0x09, 0x8C, 0x33};
  msp::Frame f;
  CHECK(msp::parse(sample, sizeof(sample), f) == ParseResult::Ok);
  CHECK(f.direction == '<');
  CHECK(f.flags == 0);
  CHECK(f.function == msp::ELRS_BACKPACK_CRSF_TLM);
  CHECK(f.size == 19);
  CHECK(f.payload == sample + msp::HEADER_LEN);  // points into the buffer
  CHECK(f.payload[0] == 0xC8);                   // CRSF sync byte

  // build() must reproduce the same bytes, and parse() must accept them.
  uint8_t built[64];
  const size_t n = msp::build(msp::ELRS_BACKPACK_CRSF_TLM, sample + 8, 19,
                              built, sizeof(built));
  CHECK(n == sizeof(sample));
  CHECK(memcmp(built, sample, sizeof(sample)) == 0);

  // Empty payload is legal: 8 header bytes + CRC.
  const size_t m = msp::build(0x0001, nullptr, 0, built, sizeof(built));
  CHECK(m == 9);
  CHECK(msp::parse(built, m, f) == ParseResult::Ok);
  CHECK(f.size == 0);

  // build() refuses a buffer that is too small instead of overflowing.
  CHECK(msp::build(0x0011, sample + 8, 19, built, 10) == 0);

  // --- Bad input: each damage must give its own error. ---
  uint8_t bad[sizeof(sample)];

  // Too short to even hold a header.
  CHECK(msp::parse(sample, 5, f) == ParseResult::TooShort);

  // Wrong first byte.
  memcpy(bad, sample, sizeof(sample));
  bad[0] = '#';
  CHECK(msp::parse(bad, sizeof(bad), f) == ParseResult::BadMagic);

  // Size field says 19 but the datagram was cut short.
  CHECK(msp::parse(sample, sizeof(sample) - 5, f) == ParseResult::BadLength);

  // Size field claims far more than we have (must not read past the end).
  memcpy(bad, sample, sizeof(sample));
  bad[6] = 0xFF;
  bad[7] = 0xFF;
  CHECK(msp::parse(bad, sizeof(bad), f) == ParseResult::BadLength);

  // One flipped bit in the payload: the CRC catches it.
  memcpy(bad, sample, sizeof(sample));
  bad[12] ^= 0x01;
  CHECK(msp::parse(bad, sizeof(bad), f) == ParseResult::BadCrc);

  // Corrupted CRC byte itself.
  memcpy(bad, sample, sizeof(sample));
  bad[sizeof(bad) - 1] ^= 0xFF;
  CHECK(msp::parse(bad, sizeof(bad), f) == ParseResult::BadCrc);

  return finish();
}
