// Host tests for bytes.h. Run: make -C test/host
#include <stdint.h>

#include "bytes.h"
#include "check.h"

int main() {
  // 0x1234 = 4660. The same two bytes give different numbers
  // depending on which one we treat as the high byte.
  const uint8_t two[] = {0x12, 0x34};
  CHECK(readBe16(two) == 0x1234);  // 4660
  CHECK(readLe16(two) == 0x3412);  // 13330

  // Signed: 0xFF 0xFE is -2 when read as int16.
  const uint8_t neg[] = {0xFF, 0xFE};
  CHECK(readBe16s(neg) == -2);
  CHECK(readBe16(neg) == 65534);

  // 24-bit, as used for "mAh used" in CRSF battery frames: 1234 mAh.
  const uint8_t mah[] = {0x00, 0x04, 0xD2};
  CHECK(readBe24(mah) == 1234);

  // 32-bit signed latitude, degrees * 10^7: 50.4501234 and -33.8.
  const uint8_t lat[] = {0x1E, 0x12, 0x13, 0xF2};
  CHECK(readBe32s(lat) == 504501234);
  CHECK_NEAR(readBe32s(lat) / 1e7, 50.4501234, 1e-9);
  const uint8_t south[] = {0xEB, 0xDA, 0x87, 0x80};
  CHECK(readBe32s(south) == -338000000);
  CHECK_NEAR(readBe32s(south) / 1e7, -33.8, 1e-9);

  // 32-bit little-endian: 0x12345678
  const uint8_t le32[] = {0x78, 0x56, 0x34, 0x12};
  CHECK(readLe32(le32) == 0x12345678);

  return finish();
}
