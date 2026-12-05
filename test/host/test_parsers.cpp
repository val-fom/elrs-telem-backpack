// Host-side tests for the portable telemetry code.
// Build & run:  make -C test/host
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "crsf.h"
#include "geojson.h"
#include "msp_v2.h"
#include "track.h"

static int failures = 0;
#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
      ++failures;                                                     \
    }                                                                 \
  } while (0)
#define NEAR(a, b, eps) CHECK(fabs((double)(a) - (double)(b)) < (eps))

static void put16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v & 0xFF; }
static void put32(uint8_t *p, int32_t v) {
  p[0] = (uint32_t)v >> 24; p[1] = (uint32_t)v >> 16; p[2] = (uint32_t)v >> 8; p[3] = v;
}

// Wraps a CRSF frame in MSP like the TX backpack does, then decodes both layers.
static crsf::DecodeResult roundTrip(uint8_t type, const uint8_t *pl, uint8_t n,
                                    crsf::Telemetry &t) {
  uint8_t cf[64], mf[96];
  size_t cl = crsf::build(type, pl, n, cf, sizeof(cf));
  size_t ml = msp::build(msp::ELRS_BACKPACK_CRSF_TLM, cf, (uint16_t)cl, mf, sizeof(mf));
  msp::Frame f;
  CHECK(msp::parse(mf, ml, f) == msp::ParseResult::Ok);
  CHECK(f.function == msp::ELRS_BACKPACK_CRSF_TLM);
  return crsf::decode(f.payload, f.size, 1234, t);
}

static void testGps() {
  uint8_t p[15];
  put32(p, 504501234);     // 50.4501234
  put32(p + 4, 305234567); // 30.5234567
  put16(p + 8, 723);       // 72.3 km/h
  put16(p + 10, 18050);    // 180.50 deg
  put16(p + 12, 1000 + 187);
  p[14] = 14;
  crsf::Telemetry t;
  CHECK(roundTrip(crsf::GPS, p, 15, t) == crsf::DecodeResult::Ok);
  NEAR(t.gps.lat, 50.4501234, 1e-7);
  NEAR(t.gps.lon, 30.5234567, 1e-7);
  NEAR(t.gps.speedKmh, 72.3, 1e-3);
  NEAR(t.gps.headingDeg, 180.5, 1e-3);
  CHECK(t.gps.altM == 187);
  CHECK(t.gps.sats == 14);
  CHECK(t.tGps == 1234);

  put32(p, -338000000);  // southern hemisphere stays negative
  CHECK(roundTrip(crsf::GPS, p, 15, t) == crsf::DecodeResult::Ok);
  NEAR(t.gps.lat, -33.8, 1e-7);
}

static void testBatteryAttitudeLinkMode() {
  crsf::Telemetry t;
  uint8_t b[8] = {0, 168, 0, 125, 0x00, 0x04, 0xD2, 63};  // 16.8V 12.5A 1234mAh 63%
  CHECK(roundTrip(crsf::BATTERY, b, 8, t) == crsf::DecodeResult::Ok);
  NEAR(t.battery.voltage, 16.8, 1e-3);
  NEAR(t.battery.current, 12.5, 1e-3);
  CHECK(t.battery.usedMah == 1234);
  CHECK(t.battery.remainingPct == 63);

  uint8_t a[6];
  put16(a, (uint16_t)(int16_t)-1745);   // -10 deg pitch
  put16(a + 2, 5236);                   // +30 deg roll
  put16(a + 4, (uint16_t)(int16_t)-15708);  // -90 deg -> 270
  CHECK(roundTrip(crsf::ATTITUDE, a, 6, t) == crsf::DecodeResult::Ok);
  NEAR(t.attitude.pitchDeg, -10.0, 0.05);
  NEAR(t.attitude.rollDeg, 30.0, 0.05);
  NEAR(t.attitude.yawDeg, 270.0, 0.05);

  uint8_t l[10] = {67, 70, 100, 9, 0, 7, 3, 72, 98, (uint8_t)-2};
  CHECK(roundTrip(crsf::LINK_STATS, l, 10, t) == crsf::DecodeResult::Ok);
  CHECK(t.link.upRssi1 == -67);
  CHECK(t.link.upLq == 100);
  CHECK(t.link.downRssi == -72);
  CHECK(t.link.downSnr == -2);

  const char *mode = "AIR\"\0";
  CHECK(roundTrip(crsf::FLIGHT_MODE, (const uint8_t *)mode, 5, t) == crsf::DecodeResult::Ok);
  CHECK(strcmp(t.flightMode, "AIR_") == 0);  // quote sanitised

  uint8_t baro[2];
  put16(baro, 10000 + 1234);  // 123.4 m
  CHECK(roundTrip(crsf::BARO_ALT, baro, 2, t) == crsf::DecodeResult::Ok);
  NEAR(t.baroAltM, 123.4, 1e-3);
  put16(baro, 0x8000 | 4000);  // 4000 m, metre mode
  CHECK(roundTrip(crsf::BARO_ALT, baro, 2, t) == crsf::DecodeResult::Ok);
  NEAR(t.baroAltM, 4000, 1e-3);
}

static void testErrors() {
  uint8_t cf[16];
  uint8_t pl[2] = {0, 50};
  size_t n = crsf::build(crsf::VARIO, pl, 2, cf, sizeof(cf));
  crsf::Telemetry t;
  cf[n - 1] ^= 0x55;
  CHECK(crsf::decode(cf, n, 0, t) == crsf::DecodeResult::BadCrc);
  CHECK(crsf::decode(cf, 3, 0, t) == crsf::DecodeResult::TooShort);

  uint8_t mf[32];
  size_t ml = msp::build(0x11, cf, (uint16_t)n, mf, sizeof(mf));
  msp::Frame f;
  mf[ml - 1] ^= 1;
  CHECK(msp::parse(mf, ml, f) == msp::ParseResult::BadCrc);
  CHECK(msp::parse(mf, ml - 2, f) == msp::ParseResult::BadLength);
  mf[1] = 'M';
  CHECK(msp::parse(mf, ml, f) == msp::ParseResult::BadMagic);

  uint8_t unk[1] = {1};
  CHECK(roundTrip(0x29, unk, 1, t) == crsf::DecodeResult::Unknown);
}

static void emitTo(const char *s, void *ctx) { ((std::string *)ctx)->append(s); }

static void testTrackAndGeoJson() {
  Track *track = new Track();
  crsf::Gps g;
  g.sats = 3;  // not usable yet
  g.lat = 50.45; g.lon = 30.52;
  CHECK(!track->add(g, 0));
  g.sats = 10;
  CHECK(track->add(g, 0));
  CHECK(!track->add(g, 100));  // did not move
  g.lat += 0.0001;             // ~11 m north
  CHECK(track->add(g, 200));
  CHECK(track->size() == 2);
  NEAR(Track::distanceM(50.45, 30.52, 50.4501, 30.52), 11.1, 0.2);

  crsf::Telemetry t;
  t.gps = g;
  t.tGps = 200;
  strcpy(t.flightMode, "ACRO");
  std::string out;
  writeLiveGeoJson(t, *track, 1200, emitTo, &out);
  CHECK(out.find("\"LineString\"") != std::string::npos);
  CHECK(out.find("\"name\":\"Home\"") != std::string::npos);
  CHECK(out.find("[30.5200000,50.4501000,0]") != std::string::npos);
  CHECK(out.find("\"age_s\":1") != std::string::npos);
  printf("geojson sample: %.160s...\n", out.c_str());

  for (int i = 0; i < 2500; ++i) {  // ring buffer wrap
    g.lat += 0.0001;
    track->add(g, 300 + i);
  }
  CHECK(track->size() == Track::CAPACITY);
  NEAR(track->at(track->size() - 1).lat, g.lat, 1e-4);
  delete track;
}

int main() {
  testGps();
  testBatteryAttitudeLinkMode();
  testErrors();
  testTrackAndGeoJson();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("all tests passed\n");
  return 0;
}
