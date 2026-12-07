// Host tests for crc8.h. Run: make -C test/host
#include <stdint.h>

#include "check.h"
#include "crc8.h"

int main() {
  // Standard check value for CRC-8/DVB-S2: the ASCII bytes "123456789"
  // must give 0xBC. Every CRC catalogue lists this, so it proves we have
  // the right polynomial, start value and bit order.
  const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(crc8_dvb_s2(digits, sizeof(digits)) == 0xBC);

  // Nothing to checksum: the start value comes back unchanged.
  CHECK(crc8_dvb_s2(digits, 0) == 0);

  // Feeding byte by byte equals feeding the whole buffer at once.
  uint8_t crc = 0;
  for (uint8_t b : digits) crc = crc8_dvb_s2_byte(crc, b);
  CHECK(crc == 0xBC);

  // One flipped bit must change the checksum.
  uint8_t damaged[sizeof(digits)];
  for (size_t i = 0; i < sizeof(digits); ++i) damaged[i] = digits[i];
  damaged[4] ^= 0x01;
  CHECK(crc8_dvb_s2(damaged, sizeof(damaged)) != 0xBC);

  return finish();
}
