#pragma once
#include <stdint.h>

#include "crsf.h"
#include "track.h"

// Writes the live overlay as a GeoJSON FeatureCollection:
//   - "Drone": current position (Point) with telemetry in properties
//   - "Track": flown path (LineString), if 2+ points
//   - "Home": first good fix (Point)
// Output goes through `emit` in small chunks so the web server can stream it.
using EmitFn = void (*)(const char *chunk, void *ctx);

void writeLiveGeoJson(const crsf::Telemetry &t, const Track &track,
                      uint32_t nowMs, EmitFn emit, void *ctx);
