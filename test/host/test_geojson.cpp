// Host tests for geojson.h / geojson.cpp. Run: make -C test/host
#include <string.h>

#include "check.h"
#include "geojson.h"

int main() {
  char buf[400];

  // No fix yet: valid GeoJSON with no features.
  track::LastFix fix;
  size_t n = geojson::build(fix, 5000, buf, sizeof(buf));
  CHECK(n == strlen(buf));
  CHECK(strcmp(buf, "{\"type\":\"FeatureCollection\",\"features\":[]}") == 0);

  // With a fix: [lon, lat] order, age in seconds.
  crsf::Gps g = {};
  g.lat = 50.1234567;
  g.lon = 30.7654321;
  g.sats = 12;
  g.altM = 180;
  g.speedKmh = 3.5f;
  CHECK(track::update(fix, g, 10000));
  n = geojson::build(fix, 17500, buf, sizeof(buf));
  CHECK(n > 0 && n == strlen(buf));
  CHECK(strstr(buf, "\"coordinates\":[30.7654321,50.1234567]") != nullptr);
  CHECK(strstr(buf, "\"age\":7") != nullptr);
  CHECK(strstr(buf, "\"sats\":12") != nullptr);
  CHECK(strstr(buf, "\"alt\":180") != nullptr);
  CHECK(strstr(buf, "\"speed\":3.5") != nullptr);
  CHECK(strstr(buf, "FPV (7s ago)") != nullptr);

  // Southern/western hemispheres keep their minus signs.
  g.lat = -33.8;
  g.lon = -70.6;
  CHECK(track::update(fix, g, 20000));
  geojson::build(fix, 20000, buf, sizeof(buf));
  CHECK(strstr(buf, "[-70.6000000,-33.8000000]") != nullptr);

  // millis() wrapping around must not give a huge age.
  fix.atMs = 0xFFFFFC18u;  // 1000 ms before the wrap
  geojson::build(fix, 1000, buf, sizeof(buf));
  CHECK(strstr(buf, "\"age\":2") != nullptr);

  // Too small a buffer: returns 0 and leaves an empty string.
  CHECK(geojson::build(fix, 1000, buf, 20) == 0);
  CHECK(buf[0] == '\0');
  CHECK(geojson::build(fix, 1000, buf, 0) == 0);

  return finish();
}
