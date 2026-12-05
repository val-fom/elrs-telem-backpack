#include "crsf.h"

#include <string.h>

#include "crc8.h"

namespace crsf {

namespace {

constexpr float RAD_TO_DEG_F = 57.29577951f;

inline uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
inline int16_t be16s(const uint8_t *p) { return (int16_t)be16(p); }
inline uint32_t be24(const uint8_t *p) {
  return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}
inline int32_t be32s(const uint8_t *p) {
  return (int32_t)(((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                   ((uint32_t)p[2] << 8) | p[3]);
}

float wrap360(float deg) {
  while (deg < 0) deg += 360.0f;
  while (deg >= 360.0f) deg -= 360.0f;
  return deg;
}

}  // namespace

DecodeResult decode(const uint8_t *frame, size_t len, uint32_t nowMs,
                    Telemetry &t, uint8_t *typeOut) {
  if (len < 4) return DecodeResult::TooShort;
  const uint8_t flen = frame[1];  // type + payload + crc
  if (flen < 2 || (size_t)flen + 2 > len) return DecodeResult::BadLength;

  const uint8_t type = frame[2];
  if (typeOut) *typeOut = type;
  const uint8_t *p = frame + 3;
  const size_t plen = flen - 2;

  if (crc8_dvb_s2(frame + 2, flen - 1) != frame[flen + 1]) {
    return DecodeResult::BadCrc;
  }

  switch (type) {
    case GPS:
      if (plen < 15) return DecodeResult::TooShort;
      t.gps.lat = be32s(p) / 1e7;
      t.gps.lon = be32s(p + 4) / 1e7;
      t.gps.speedKmh = be16(p + 8) / 10.0f;
      t.gps.headingDeg = be16(p + 10) / 100.0f;
      t.gps.altM = (int32_t)be16(p + 12) - 1000;
      t.gps.sats = p[14];
      t.tGps = nowMs;
      return DecodeResult::Ok;

    case VARIO:
      if (plen < 2) return DecodeResult::TooShort;
      t.varioMs = be16s(p) / 100.0f;
      t.tVario = nowMs;
      return DecodeResult::Ok;

    case BATTERY:
      if (plen < 8) return DecodeResult::TooShort;
      t.battery.voltage = be16(p) / 10.0f;
      t.battery.current = be16(p + 2) / 10.0f;
      t.battery.usedMah = be24(p + 4);
      t.battery.remainingPct = p[7];
      t.tBattery = nowMs;
      return DecodeResult::Ok;

    case BARO_ALT: {
      if (plen < 2) return DecodeResult::TooShort;
      const uint16_t raw = be16(p);
      // MSB clear: decimetres with +10000 offset; MSB set: whole metres.
      t.baroAltM = (raw & 0x8000) ? (float)(raw & 0x7FFF)
                                  : ((int32_t)raw - 10000) / 10.0f;
      t.tBaro = nowMs;
      return DecodeResult::Ok;
    }

    case LINK_STATS:
      if (plen < 10) return DecodeResult::TooShort;
      t.link.upRssi1 = -(int16_t)p[0];
      t.link.upRssi2 = -(int16_t)p[1];
      t.link.upLq = p[2];
      t.link.upSnr = (int8_t)p[3];
      t.link.activeAntenna = p[4];
      t.link.rfMode = p[5];
      t.link.upTxPowerIdx = p[6];
      t.link.downRssi = -(int16_t)p[7];
      t.link.downLq = p[8];
      t.link.downSnr = (int8_t)p[9];
      t.tLink = nowMs;
      return DecodeResult::Ok;

    case ATTITUDE:
      if (plen < 6) return DecodeResult::TooShort;
      t.attitude.pitchDeg = be16s(p) / 10000.0f * RAD_TO_DEG_F;
      t.attitude.rollDeg = be16s(p + 2) / 10000.0f * RAD_TO_DEG_F;
      t.attitude.yawDeg = wrap360(be16s(p + 4) / 10000.0f * RAD_TO_DEG_F);
      t.tAttitude = nowMs;
      return DecodeResult::Ok;

    case FLIGHT_MODE: {
      size_t n = 0;
      while (n < plen && n < sizeof(t.flightMode) - 1 && p[n] != 0) {
        const char c = (char)p[n];
        // Keep it safe to embed in JSON/CSV.
        t.flightMode[n] = (c < 0x20 || c > 0x7E || c == '"' || c == '\\' || c == ',') ? '_' : c;
        ++n;
      }
      t.flightMode[n] = 0;
      t.tMode = nowMs;
      return DecodeResult::Ok;
    }

    default:
      return DecodeResult::Unknown;
  }
}

size_t build(uint8_t type, const uint8_t *payload, uint8_t payloadLen,
             uint8_t *buf, size_t bufLen, uint8_t sync) {
  const size_t total = (size_t)payloadLen + 4;
  if (total > bufLen || payloadLen > 60) return 0;
  buf[0] = sync;
  buf[1] = (uint8_t)(payloadLen + 2);
  buf[2] = type;
  if (payloadLen) memcpy(buf + 3, payload, payloadLen);
  buf[3 + payloadLen] = crc8_dvb_s2(buf + 2, payloadLen + 1);
  return total;
}

const char *typeName(uint8_t type) {
  switch (type) {
    case GPS: return "GPS";
    case VARIO: return "VARIO";
    case BATTERY: return "BATTERY";
    case BARO_ALT: return "BARO_ALT";
    case HEARTBEAT: return "HEARTBEAT";
    case LINK_STATS: return "LINK_STATS";
    case ATTITUDE: return "ATTITUDE";
    case FLIGHT_MODE: return "FLIGHT_MODE";
    default: return "UNKNOWN";
  }
}

const char *decodeResultName(DecodeResult r) {
  switch (r) {
    case DecodeResult::Ok: return "ok";
    case DecodeResult::Unknown: return "unknown_type";
    case DecodeResult::TooShort: return "too_short";
    case DecodeResult::BadLength: return "bad_length";
    case DecodeResult::BadCrc: return "bad_crc";
  }
  return "?";
}

}  // namespace crsf
