// Host tests for trail.h / trail.cpp. Run: make -C test/host
#include "check.h"
#include "trail.h"

// About 1 m of latitude, in degrees (1 degree of latitude is ~111 km).
constexpr double M = 1.0 / 111195.0;

int main() {
  // Distance: 100 m north, and ~100 m east at 50 degrees latitude.
  CHECK_NEAR(trail::distanceM(50.0, 30.0, 50.0 + 100 * M, 30.0), 100.0, 0.1);
  const double eastDeg = 100 * M / cos(50.0 * 3.14159265358979323846 / 180.0);
  CHECK_NEAR(trail::distanceM(50.0, 30.0, 50.0, 30.0 + eastDeg), 100.0, 0.1);
  CHECK_NEAR(trail::distanceM(10.0, 20.0, 10.0, 20.0), 0.0, 1e-9);

  trail::Trail t;
  CHECK(t.size() == 0);

  // The first point is always added.
  CHECK(t.add(10.0, 20.0));
  CHECK(t.size() == 1);

  // GPS noise of 1-2 m is skipped; a 5 m step is added.
  CHECK(!t.add(10.0 + 1 * M, 20.0));
  CHECK(!t.add(10.0 + 2 * M, 20.0));
  CHECK(t.add(10.0 + 5 * M, 20.0));
  CHECK(t.size() == 2);
  CHECK_NEAR(t.at(0).lat, 10.0, 1e-12);  // oldest first
  CHECK_NEAR(t.at(1).lat, 10.0 + 5 * M, 1e-12);

  // The skip compares with the last *stored* point: many small steps in a
  // row still add a point once they sum up to MIN_STEP_M.
  t.clear();
  t.add(10.0, 20.0);
  int added = 0;
  for (int i = 1; i <= 10; ++i)
    added += t.add(10.0 + i * 1.6 * M, 20.0) ? 1 : 0;
  CHECK(added == 5);  // 1.6 m steps: added at 3.2, 6.4, 9.6, 12.8 and 16 m

  // Full ring: the oldest points make room, order stays oldest -> newest.
  t.clear();
  const size_t total = trail::CAPACITY + 100;
  for (size_t i = 0; i < total; ++i) CHECK(t.add(10.0 + i * 10 * M, 20.0));
  CHECK(t.size() == trail::CAPACITY);
  CHECK_NEAR(t.at(0).lat, 10.0 + 100 * 10 * M, 1e-9);  // point #100
  CHECK_NEAR(t.at(trail::CAPACITY - 1).lat, 10.0 + (total - 1) * 10 * M, 1e-9);

  t.clear();
  CHECK(t.size() == 0);

  return finish();
}
