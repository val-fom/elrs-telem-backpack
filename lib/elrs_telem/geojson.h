#pragma once
#include <stddef.h>
#include <stdint.h>

#include "track.h"

// Turns the last good fix into GeoJSON for the map app (Guru Maps).
//
// Always a FeatureCollection, so the answer has the same shape before the
// first fix (no features) and after it (one Point). GeoJSON wants
// [longitude, latitude] -- the opposite of how people say it.
//
// The point carries its age: when the drone is switched off or the link is
// lost, the map keeps showing the last place we saw it, and "age" tells how
// stale that place is.

namespace geojson {

// Writes a NUL-terminated string into `out` and returns its length. Returns
// 0 if `cap` is too small (the buffer then holds an empty string).
size_t build(const track::LastFix& fix, uint32_t nowMs, char* out, size_t cap);

}  // namespace geojson
