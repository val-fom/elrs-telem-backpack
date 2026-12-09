#pragma once
#include <stdint.h>

#include "crsf.h"

// Keeps the last GPS position we can trust.
//
// Without a satellite fix the GPS module still sends numbers, but they are
// garbage (we saw positions in the Pacific with 0 satellites). Anything that
// shows a position on a map should read it from here, not from the raw frames.

namespace track {

// Fewer satellites than this and the position is not trusted.
constexpr uint8_t MIN_SATS = 6;

struct LastFix {
  bool valid = false;  // false until the first good point arrives
  crsf::Gps gps = {};
  uint32_t atMs = 0;  // when it arrived (millis() on the board)
};

// Offers a new GPS point. Stores it and returns true if it is good enough;
// otherwise leaves `fix` untouched and returns false.
bool update(LastFix& fix, const crsf::Gps& gps, uint32_t nowMs);

}  // namespace track
