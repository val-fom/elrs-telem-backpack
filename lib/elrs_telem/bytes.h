#pragma once
#include <stdint.h>

// Reading multi-byte numbers out of a byte buffer.
//
// A number bigger than 255 does not fit in one byte, so protocols split it
// across several bytes. The only question is the ORDER of those bytes:
//
//   value 0x1234 (4660)
//   little-endian: 34 12   lowest byte first   (used by MSP)
//   big-endian:    12 34   highest byte first  (used by CRSF)
//
// "<< 8" moves a byte 8 bits to the left, i.e. multiplies it by 256,
// and "|" glues the pieces together:  0x12 << 8 | 0x34  ==  0x1234.

inline uint16_t readLe16(const uint8_t *p) {
  return (uint16_t)(p[0] | (p[1] << 8));
}

inline uint16_t readBe16(const uint8_t *p) {
  return (uint16_t)((p[0] << 8) | p[1]);
}

inline int16_t readBe16s(const uint8_t *p) {
  return (int16_t)readBe16(p);  // same bits, read as a signed number
}

inline uint32_t readBe24(const uint8_t *p) {
  return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}

inline int32_t readBe32s(const uint8_t *p) {
  return (int32_t)(((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                   ((uint32_t)p[2] << 8) | p[3]);
}

inline uint32_t readLe32(const uint8_t *p) {
  return (uint32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                    ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}
