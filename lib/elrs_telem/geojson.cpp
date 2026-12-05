#include "geojson.h"

#include <stdio.h>

void writeLiveGeoJson(const crsf::Telemetry &t, const Track &track,
                      uint32_t nowMs, EmitFn emit, void *ctx) {
  char b[384];
  bool first = true;
  auto sep = [&]() {
    if (!first) emit(",", ctx);
    first = false;
  };

  emit("{\"type\":\"FeatureCollection\",\"features\":[", ctx);

  if (t.tGps && gpsUsable(t.gps)) {
    const uint32_t ageS = (nowMs - t.tGps) / 1000;
    sep();
    snprintf(b, sizeof(b),
             "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\","
             "\"coordinates\":[%.7f,%.7f,%ld]},\"properties\":{"
             "\"name\":\"Drone\",\"description\":\"%.0f km/h, %ld m, %u sats, "
             "%.1f V, age %lu s\",\"sats\":%u,\"speed_kmh\":%.1f,"
             "\"heading\":%.1f,\"alt_m\":%ld,\"vbat\":%.2f,\"mode\":\"%s\","
             "\"age_s\":%lu}}",
             t.gps.lon, t.gps.lat, (long)t.gps.altM, t.gps.speedKmh,
             (long)t.gps.altM, t.gps.sats, t.battery.voltage,
             (unsigned long)ageS, t.gps.sats, t.gps.speedKmh,
             t.gps.headingDeg, (long)t.gps.altM, t.battery.voltage,
             t.flightMode, (unsigned long)ageS);
    emit(b, ctx);
  }

  if (track.size() >= 2) {
    sep();
    emit("{\"type\":\"Feature\",\"geometry\":{\"type\":\"LineString\","
         "\"coordinates\":[", ctx);
    for (size_t i = 0; i < track.size(); ++i) {
      const Track::Point &p = track.at(i);
      snprintf(b, sizeof(b), "%s[%.6f,%.6f]", i ? "," : "", p.lon, p.lat);
      emit(b, ctx);
    }
    emit("]},\"properties\":{\"name\":\"Track\"}}", ctx);
  }

  if (track.hasHome()) {
    const Track::Point &h = track.home();
    sep();
    snprintf(b, sizeof(b),
             "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\","
             "\"coordinates\":[%.6f,%.6f]},\"properties\":{\"name\":\"Home\"}}",
             h.lon, h.lat);
    emit(b, ctx);
  }

  emit("]}", ctx);
}
