#include "trail.h"

#include <math.h>

namespace trail {

namespace {
constexpr double EARTH_RADIUS_M = 6371000.0;
constexpr double DEG_TO_RAD = 3.14159265358979323846 / 180.0;
}  // namespace

double distanceM(double lat1, double lon1, double lat2, double lon2) {
  // Treat the small patch of the earth as flat: north-south and east-west
  // distances, then Pythagoras. East-west degrees shrink with cos(latitude).
  const double meanLat = (lat1 + lat2) / 2 * DEG_TO_RAD;
  const double x = (lon2 - lon1) * DEG_TO_RAD * cos(meanLat);
  const double y = (lat2 - lat1) * DEG_TO_RAD;
  return EARTH_RADIUS_M * sqrt(x * x + y * y);
}

bool Trail::add(double lat, double lon) {
  if (count_ > 0) {
    const Point last = at(count_ - 1);
    if (distanceM(last.lat, last.lon, lat, lon) < MIN_STEP_M) return false;
  }
  points_[head_] = {lat, lon};
  head_ = (head_ + 1) % CAPACITY;
  if (count_ < CAPACITY) ++count_;
  return true;
}

Point Trail::at(size_t i) const {
  // The oldest point sits right after the newest one once the ring is full;
  // before that, at index 0.
  const size_t oldest = (head_ + CAPACITY - count_) % CAPACITY;
  return points_[(oldest + i) % CAPACITY];
}

}  // namespace trail
