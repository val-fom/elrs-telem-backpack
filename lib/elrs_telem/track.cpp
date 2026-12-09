#include "track.h"

namespace track {

bool update(LastFix& fix, const crsf::Gps& gps, uint32_t nowMs) {
  if (gps.sats < MIN_SATS) return false;
  if (gps.lat < -90.0 || gps.lat > 90.0) return false;
  if (gps.lon < -180.0 || gps.lon > 180.0) return false;

  fix.valid = true;
  fix.gps = gps;
  fix.atMs = nowMs;
  return true;
}

}  // namespace track
