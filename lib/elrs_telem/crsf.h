#pragma once
#include <stddef.h>
#include <stdint.h>

// CRSF telemetry frames: [sync][len][type][payload...][crc]
// len counts type + payload + crc. CRC-8/DVB-S2 over type + payload.
// All multi-byte fields are big-endian.

namespace crsf {

enum FrameType : uint8_t {
  GPS = 0x02,
  VARIO = 0x07,
  BATTERY = 0x08,
  BARO_ALT = 0x09,
  HEARTBEAT = 0x0B,
  LINK_STATS = 0x14,
  ATTITUDE = 0x1E,
  FLIGHT_MODE = 0x21,
};

struct Gps {
  double lat = 0, lon = 0;   // degrees
  float speedKmh = 0;        // ground speed
  float headingDeg = 0;
  int32_t altM = 0;          // GPS altitude, metres (MSL)
  uint8_t sats = 0;
};

struct Battery {
  float voltage = 0;     // V
  float current = 0;     // A
  uint32_t usedMah = 0;
  uint8_t remainingPct = 0;
};

struct Attitude {
  float pitchDeg = 0, rollDeg = 0, yawDeg = 0;
};

struct LinkStats {
  int16_t upRssi1 = 0, upRssi2 = 0;  // dBm (negative)
  uint8_t upLq = 0;
  int8_t upSnr = 0;
  uint8_t activeAntenna = 0;
  uint8_t rfMode = 0;
  uint8_t upTxPowerIdx = 0;
  int16_t downRssi = 0;
  uint8_t downLq = 0;
  int8_t downSnr = 0;
};

struct Telemetry {
  Gps gps;
  Battery battery;
  Attitude attitude;
  LinkStats link;
  float varioMs = 0;      // vertical speed m/s
  float baroAltM = 0;     // barometric altitude m
  char flightMode[17] = {0};

  // millis() of last update for each item, 0 = never seen
  uint32_t tGps = 0, tBattery = 0, tAttitude = 0, tLink = 0, tVario = 0,
           tBaro = 0, tMode = 0;
};

enum class DecodeResult : uint8_t { Ok, Unknown, TooShort, BadLength, BadCrc };

// Validates and decodes one CRSF frame into t. Sets *typeOut to the frame type.
DecodeResult decode(const uint8_t *frame, size_t len, uint32_t nowMs,
                    Telemetry &t, uint8_t *typeOut = nullptr);

// Wraps a payload into a CRSF frame (for demo mode and tests). Returns length.
size_t build(uint8_t type, const uint8_t *payload, uint8_t payloadLen,
             uint8_t *buf, size_t bufLen, uint8_t sync = 0xEA);

const char *typeName(uint8_t type);
const char *decodeResultName(DecodeResult r);

}  // namespace crsf
