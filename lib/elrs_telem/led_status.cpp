#include "led_status.h"

namespace led {

void Status::begin(uint32_t nowMs) {
  bootAtMs_ = nowMs;
}

void Status::fault() {
  fault_ = true;
}

void Status::onFrame(uint32_t nowMs) {
  anyFrame_ = true;
  lastFrameMs_ = nowMs;
}

void Status::onGps(uint32_t nowMs, bool goodFix) {
  // A GPS point is also a frame.
  onFrame(nowMs);
  anyGps_ = true;
  lastGpsGood_ = goodFix;
  lastGpsMs_ = nowMs;
}

State Status::state(uint32_t nowMs) const {
  if (fault_) return State::Fault;
  if (nowMs - bootAtMs_ < BOOT_MS) return State::Boot;
  if (!anyFrame_ || nowMs - lastFrameMs_ >= STALE_MS) return State::Waiting;
  if (anyGps_ && lastGpsGood_ && nowMs - lastGpsMs_ < FIX_FRESH_MS) {
    return State::GoodFix;
  }
  return State::BadFix;
}

bool Status::ledOn(uint32_t nowMs) const {
  const State s = state(nowMs);
  const uint32_t t = nowMs % PERIOD_MS;  // position inside the pattern

  bool on = false;
  switch (s) {
    case State::Fault:
      return (nowMs / FLASH_MS) % 2 == 0;  // no GPS flash on top
    case State::Boot: {
      const uint32_t b = nowMs - bootAtMs_;
      if (b < BOOT_ON_MS) return true;
      return ((b - BOOT_ON_MS) / FLASH_MS) % 2 == 0;  // on, off, on, off...
    }
    case State::Waiting:
      on = t < SLOW_ON_MS;
      break;
    case State::BadFix:  // on, off, on, then a long pause
      on = t < FLASH_MS || (t >= 2 * FLASH_MS && t < 3 * FLASH_MS);
      break;
    case State::GoodFix:
      on = true;
      break;
  }

  // Short flash for a fresh GPS point: flip whatever the pattern shows.
  if (anyGps_ && nowMs - lastGpsMs_ < GPS_FLASH_MS) on = !on;
  return on;
}

}  // namespace led
