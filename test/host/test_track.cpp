// Host tests for track.h / track.cpp. Run: make -C test/host
#include <stdint.h>

#include "check.h"
#include "track.h"

static crsf::Gps point(double lat, double lon, uint8_t sats) {
  crsf::Gps g = {};
  g.lat = lat;
  g.lon = lon;
  g.sats = sats;
  return g;
}

int main() {
  track::LastFix fix;
  CHECK(!fix.valid);

  // Cold start: 0 satellites, garbage position. Must be ignored.
  CHECK(!track::update(fix, point(-28.5, -5.0, 0), 1000));
  CHECK(!fix.valid);

  // Just below the threshold is still ignored.
  CHECK(!track::update(fix, point(50.45, 30.52, track::MIN_SATS - 1), 2000));
  CHECK(!fix.valid);

  // Exactly the threshold is accepted and stored with its time.
  CHECK(track::update(fix, point(50.45, 30.52, track::MIN_SATS), 3000));
  CHECK(fix.valid);
  CHECK_NEAR(fix.gps.lat, 50.45, 1e-9);
  CHECK_NEAR(fix.gps.lon, 30.52, 1e-9);
  CHECK(fix.atMs == 3000);

  // A bad point afterwards must not overwrite the last good one.
  CHECK(!track::update(fix, point(-28.5, -5.0, 0), 4000));
  CHECK(fix.valid);
  CHECK_NEAR(fix.gps.lat, 50.45, 1e-9);
  CHECK(fix.atMs == 3000);

  // A newer good point replaces it.
  CHECK(track::update(fix, point(50.46, 30.53, 11), 5000));
  CHECK_NEAR(fix.gps.lat, 50.46, 1e-9);
  CHECK(fix.gps.sats == 11);
  CHECK(fix.atMs == 5000);

  // Out-of-range coordinates are rejected even with many satellites.
  CHECK(!track::update(fix, point(91.0, 30.0, 12), 6000));
  CHECK(!track::update(fix, point(-91.0, 30.0, 12), 6000));
  CHECK(!track::update(fix, point(50.0, 181.0, 12), 6000));
  CHECK(!track::update(fix, point(50.0, -181.0, 12), 6000));
  CHECK(fix.atMs == 5000);

  return finish();
}
