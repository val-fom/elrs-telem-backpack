#pragma once
#include <stddef.h>
#include <stdint.h>

// CRC-8/DVB-S2: polynomial 0xD5, start value 0, no reflection.
// Both MSPv2 and CRSF end every frame with this checksum, so the receiver
// can tell a damaged frame from a good one.
//
// Idea: treat the bytes as one long number and keep only the remainder of
// a division by the polynomial. One bit flipped anywhere changes it.

inline uint8_t crc8_dvb_s2_byte(uint8_t crc, uint8_t b) {
  crc ^= b;
  for (int i = 0; i < 8; ++i) {
    // If the top bit is set, shift and "subtract" the polynomial (xor).
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  }
  return crc;
}

inline uint8_t crc8_dvb_s2(const uint8_t* data, size_t len, uint8_t crc = 0) {
  for (size_t i = 0; i < len; ++i) crc = crc8_dvb_s2_byte(crc, data[i]);
  return crc;
}
