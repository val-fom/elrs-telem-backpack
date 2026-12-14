#pragma once
#include <stddef.h>

// The path the drone has flown: kept GPS points, oldest first.
//
// Lives in RAM only, so a reset starts a new trail. A fixed-size ring
// buffer: when it is full, the oldest point makes room for the new one, so
// the memory use never grows (CAPACITY * 16 bytes, about 16 KB).
//
// A drone standing still still "moves" by a metre or two (GPS noise).
// Points closer than MIN_STEP_M to the previous one are skipped, so a drone
// on the table does not fill the trail with a knot of tiny lines.

namespace trail {

constexpr size_t CAPACITY = 1000;
constexpr double MIN_STEP_M = 3.0;

struct Point {
  double lat;
  double lon;
};

// Distance in metres between two points. Flat-earth approximation: fine
// for the few metres to few kilometres between neighbouring points.
double distanceM(double lat1, double lon1, double lat2, double lon2);

class Trail {
 public:
  // Adds a point unless it is closer than MIN_STEP_M to the last one.
  // Returns true if it was added.
  bool add(double lat, double lon);

  size_t size() const {
    return count_;
  }
  Point at(size_t i) const;  // i = 0 is the oldest point; i < size()
  void clear() {
    head_ = count_ = 0;
  }

 private:
  Point points_[CAPACITY] = {};
  size_t head_ = 0;   // where the next point goes
  size_t count_ = 0;  // how many points are stored
};

}  // namespace trail
