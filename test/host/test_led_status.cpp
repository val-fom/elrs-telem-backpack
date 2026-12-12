// Host tests for led_status.h / led_status.cpp. Run: make -C test/host
#include <stdint.h>

#include "check.h"
#include "led_status.h"

using led::State;

// Counts how many ms the LED is on in [from, from + len).
static uint32_t onTime(const led::Status& s, uint32_t from, uint32_t len) {
  uint32_t n = 0;
  for (uint32_t t = from; t != from + len; ++t) n += s.ledOn(t) ? 1 : 0;
  return n;
}

// Plays time forward from `from` for `len` ms, delivering a frame every
// 250 ms (like the backpack does), and counts on-time and flashes.
struct Seen {
  uint32_t onMs = 0, flashes = 0;
};
static Seen playWithFrames(led::Status& s, uint32_t from, uint32_t len) {
  Seen r;
  bool prev = s.ledOn(from - 1);
  for (uint32_t t = from; t != from + len; ++t) {
    if (t % 250 == 0) s.onFrame(t);
    const bool cur = s.ledOn(t);
    r.onMs += cur ? 1 : 0;
    if (cur && !prev) ++r.flashes;
    prev = cur;
  }
  return r;
}

// Counts off->on edges in [from, from + len): how many flashes are seen.
static uint32_t flashes(const led::Status& s, uint32_t from, uint32_t len) {
  uint32_t n = 0;
  bool prev = s.ledOn(from - 1);
  for (uint32_t t = from; t != from + len; ++t) {
    const bool cur = s.ledOn(t);
    if (cur && !prev) ++n;
    prev = cur;
  }
  return n;
}

static void testBoot() {
  led::Status s;
  s.begin(0);
  CHECK(s.state(0) == State::Boot);
  CHECK(s.ledOn(0));
  CHECK(s.ledOn(999));  // first second: solid on
  CHECK(onTime(s, 0, led::BOOT_ON_MS) == led::BOOT_ON_MS);

  // Then three fast flashes: on 1000-1099, 1200-1299, 1400-1499.
  CHECK(s.ledOn(1050));
  CHECK(!s.ledOn(1150));
  CHECK(s.ledOn(1250));
  CHECK(!s.ledOn(1350));
  CHECK(s.ledOn(1450));
  CHECK(!s.ledOn(1550));
  CHECK(flashes(s, led::BOOT_ON_MS + 1, led::BOOT_MS - led::BOOT_ON_MS) == 2);

  // Boot over, nothing heard yet: Waiting.
  CHECK(s.state(led::BOOT_MS - 1) == State::Boot);
  CHECK(s.state(led::BOOT_MS) == State::Waiting);
}

static void testWaitingSlowBlink() {
  led::Status s;
  s.begin(0);
  const uint32_t t0 = 4000;  // a multiple of PERIOD_MS, after boot
  CHECK(s.state(t0) == State::Waiting);
  CHECK(onTime(s, t0, led::PERIOD_MS) == led::SLOW_ON_MS);
  CHECK(flashes(s, t0, 3 * led::PERIOD_MS) == 3);  // once per period
}

static void testBadFixDoubleBlink() {
  led::Status s;
  s.begin(0);
  const uint32_t t0 = 4000;
  // Frames keep coming, but the only GPS point had too few satellites.
  s.onGps(t0 - 500, false);
  CHECK(s.state(t0) == State::BadFix);
  const Seen r = playWithFrames(s, t0, led::PERIOD_MS);
  CHECK(r.flashes == 2);
  CHECK(r.onMs == 2 * led::FLASH_MS);
}

static void testFramesWithoutGpsAreBadFix() {
  led::Status s;
  s.begin(0);
  s.onFrame(3000);
  CHECK(s.state(3000) == State::BadFix);
}

static void testGoodFixSolidWithGpsFlash() {
  led::Status s;
  s.begin(0);
  s.onGps(4000, true);
  CHECK(s.state(4000) == State::GoodFix);
  // Right after the point: the short flash flips the LED off.
  CHECK(!s.ledOn(4000));
  CHECK(!s.ledOn(4000 + led::GPS_FLASH_MS - 1));
  // Afterwards solid on (frames keep the link fresh).
  const Seen r = playWithFrames(s, 4000 + led::GPS_FLASH_MS, 2000);
  CHECK(r.onMs == 2000);
}

static void testGpsFlashInWaitingAndBadFix() {
  led::Status s;
  s.begin(0);
  // BadFix at t=4000 sits in the pause of the double blink (LED off);
  // a bad GPS point there flips it on for a moment.
  s.onFrame(4000);
  const uint32_t t = 4000 + 1000;
  s.onFrame(t - 100);
  CHECK(s.state(t) == State::BadFix);
  CHECK(!s.ledOn(t));
  s.onGps(t, false);
  CHECK(s.ledOn(t));
  CHECK(!s.ledOn(t + led::GPS_FLASH_MS));
}

static void testStaleFallsBackToWaiting() {
  led::Status s;
  s.begin(0);
  s.onGps(5000, true);
  CHECK(s.state(5000) == State::GoodFix);
  CHECK(s.state(5000 + led::STALE_MS - 1) == State::GoodFix);
  // Radio switched off: no more frames. The LED shows "now", not history.
  CHECK(s.state(5000 + led::STALE_MS) == State::Waiting);
  // Frames come back, the last good point is still fresh: GoodFix again.
  s.onFrame(9000);
  CHECK(s.state(9000) == State::GoodFix);
}

static void testOldFixIsNotGood() {
  led::Status s;
  s.begin(0);
  s.onGps(2000, true);
  // Frames keep coming, but no new GPS point for FIX_FRESH_MS.
  const uint32_t t = 2000 + led::FIX_FRESH_MS;
  s.onFrame(t - 100);
  CHECK(s.state(t - 1) == State::GoodFix);
  CHECK(s.state(t) == State::BadFix);
}

static void testBadPointReplacesGood() {
  led::Status s;
  s.begin(0);
  s.onGps(3000, true);
  s.onGps(6000, false);
  CHECK(s.state(6000) == State::BadFix);
}

static void testFaultWins() {
  led::Status s;
  s.begin(0);
  s.fault();
  CHECK(s.state(0) == State::Fault);  // even during boot
  s.onGps(5000, true);
  CHECK(s.state(5000) == State::Fault);
  // Fast blink: 100 on / 100 off, 10 flashes a second, no GPS flash on top.
  CHECK(flashes(s, 6000, 1000) == 5);
  CHECK(onTime(s, 6000, 1000) == 500);
}

static void testMillisWrap() {
  // millis() wraps to 0 after ~49 days. Start just before the wrap.
  const uint32_t t0 = 0xFFFFFFFFu - 500;
  led::Status s;
  s.begin(t0);
  CHECK(s.state(t0 + 1000) == State::Boot);  // crosses the wrap
  CHECK(s.state(t0 + led::BOOT_MS) == State::Waiting);
  s.onGps(t0 + 2000, true);
  CHECK(s.state(t0 + 2500) == State::GoodFix);
  CHECK(s.state(t0 + 2000 + led::STALE_MS) == State::Waiting);
}

int main() {
  testBoot();
  testWaitingSlowBlink();
  testBadFixDoubleBlink();
  testFramesWithoutGpsAreBadFix();
  testGoodFixSolidWithGpsFlash();
  testGpsFlashInWaitingAndBadFix();
  testStaleFallsBackToWaiting();
  testOldFixIsNotGood();
  testBadPointReplacesGood();
  testFaultWins();
  testMillisWrap();
  return finish();
}
