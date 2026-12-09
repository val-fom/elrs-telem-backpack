#include "geojson.h"

#include <stdio.h>

namespace geojson {

size_t build(const track::LastFix& fix, uint32_t nowMs, char* out, size_t cap) {
  if (cap == 0) return 0;
  out[0] = '\0';

  int n;
  if (!fix.valid) {
    n = snprintf(out, cap, "{\"type\":\"FeatureCollection\",\"features\":[]}");
  } else {
    const uint32_t ageS = (nowMs - fix.atMs) / 1000;  // wraps correctly
    n = snprintf(
        out, cap,
        "{\"type\":\"FeatureCollection\",\"features\":[{"
        "\"type\":\"Feature\","
        "\"geometry\":{\"type\":\"Point\",\"coordinates\":[%.7f,%.7f]},"
        "\"properties\":{\"name\":\"FPV (%lus ago)\","
        "\"age\":%lu,\"sats\":%u,\"alt\":%ld,\"speed\":%.1f}}]}",
        fix.gps.lon, fix.gps.lat, (unsigned long)ageS, (unsigned long)ageS,
        (unsigned)fix.gps.sats, (long)fix.gps.altM, (double)fix.gps.speedKmh);
  }
  if (n < 0 || (size_t)n >= cap) {
    out[0] = '\0';
    return 0;
  }
  return (size_t)n;
}

}  // namespace geojson
