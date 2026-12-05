#pragma once
#include <stddef.h>
#include <stdint.h>

#include "crsf.h"

// Flight track kept in RAM for the live GeoJSON overlay.
// Ring buffer: when full, the oldest points are dropped.
class Track {
 public:
  static constexpr size_t CAPACITY = 2000;

  struct Point {
    float lat, lon;     // float keeps ~1 m precision, halves RAM
    int16_t altM;
    uint32_t tMs;
  };

  // Adds a fix if it moved at least minMoveM from the last stored point.
  // Returns true if the point was stored.
  bool add(const crsf::Gps &g, uint32_t tMs, float minMoveM = 3.0f);

  void clear();
  size_t size() const { return count_; }
  const Point &at(size_t i) const;  // 0 = oldest

  bool hasHome() const { return hasHome_; }
  const Point &home() const { return home_; }

  static float distanceM(double lat1, double lon1, double lat2, double lon2);

 private:
  Point buf_[CAPACITY];
  size_t head_ = 0, count_ = 0;
  Point home_{};
  bool hasHome_ = false;
};

// Minimum quality for a fix to be shown and stored.
inline bool gpsUsable(const crsf::Gps &g) {
  return g.sats >= 5 && !(g.lat == 0 && g.lon == 0);
}
