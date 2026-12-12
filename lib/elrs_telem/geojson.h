#pragma once
#include <stddef.h>
#include <stdint.h>

#include "track.h"
#include "trail.h"

// Turns the last good fix (and the trail) into GeoJSON for the map app
// (Guru Maps).
//
// Always a FeatureCollection, so the answer has the same shape before the
// first fix (no features) and after it. GeoJSON wants [longitude, latitude]
// -- the opposite of how people say it.
//
// The point carries its age: when the drone is switched off or the link is
// lost, the map keeps showing the last place we saw it, and "age" tells how
// stale that place is.

namespace geojson {

// Writes a NUL-terminated string into `out` and returns its length. Returns
// 0 if `cap` is too small (the buffer then holds an empty string).
// Only the point, no trail.
size_t build(const track::LastFix& fix, uint32_t nowMs, char* out, size_t cap);

// How the trail line looks. "stroke" and "stroke-width" are the usual
// simplestyle property names for line colour and width.
constexpr char TRAIL_COLOR[] = "#FFD600";  // yellow
constexpr int TRAIL_WIDTH = 2;

// The full answer, trail included, can be ~15 KB: too big to build in one
// buffer on the stack. stream() hands it out in pieces of at most CHUNK
// bytes; the web server sends each piece as soon as it is ready.
constexpr size_t CHUNK = 512;
using Write = void (*)(void* ctx, const char* text, size_t len);

// Features, in drawing order: the trail as a LineString (only with 2 or more
// points), then the point on top of it.
void stream(const track::LastFix& fix, const trail::Trail& trail,
            uint32_t nowMs, Write write, void* ctx);

}  // namespace geojson
