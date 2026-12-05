#include "track.h"

#include <math.h>

bool Track::add(const crsf::Gps &g, uint32_t tMs, float minMoveM) {
  if (!gpsUsable(g)) return false;
  const Point p{(float)g.lat, (float)g.lon, (int16_t)g.altM, tMs};

  if (!hasHome_) {
    home_ = p;
    hasHome_ = true;
  }
  if (count_ > 0) {
    const Point &last = at(count_ - 1);
    if (distanceM(last.lat, last.lon, p.lat, p.lon) < minMoveM) return false;
  }

  buf_[(head_ + count_) % CAPACITY] = p;
  if (count_ < CAPACITY) {
    ++count_;
  } else {
    head_ = (head_ + 1) % CAPACITY;
  }
  return true;
}

void Track::clear() {
  head_ = count_ = 0;
  hasHome_ = false;
}

const Track::Point &Track::at(size_t i) const {
  return buf_[(head_ + i) % CAPACITY];
}

float Track::distanceM(double lat1, double lon1, double lat2, double lon2) {
  // Equirectangular approximation: plenty for metres-scale filtering.
  const double kDegToRad = 0.017453292519943295;
  const double x = (lon2 - lon1) * kDegToRad * cos((lat1 + lat2) * 0.5 * kDegToRad);
  const double y = (lat2 - lat1) * kDegToRad;
  return (float)(sqrt(x * x + y * y) * 6371000.0);
}
