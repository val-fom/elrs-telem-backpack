#pragma once
#include <stddef.h>
#include <stdint.h>

// CRC-8/DVB-S2 (polynomial 0xD5). Used by both MSPv2 and CRSF.
inline uint8_t crc8_dvb_s2_byte(uint8_t crc, uint8_t b) {
  crc ^= b;
  for (int i = 0; i < 8; ++i) {
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
  }
  return crc;
}

inline uint8_t crc8_dvb_s2(const uint8_t *data, size_t len, uint8_t crc = 0) {
  for (size_t i = 0; i < len; ++i) crc = crc8_dvb_s2_byte(crc, data[i]);
  return crc;
}
