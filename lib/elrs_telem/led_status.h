#pragma once
#include <stdint.h>

// What the status LED should show, as a function of time.
//
// No Arduino here: the class only decides "on" or "off" for a given moment,
// main.cpp writes that to the pin. So every state can be tested on the host.
//
// States, highest priority first:
//   Fault    init failed                      fast continuous blink
//   Boot     first ~1.6 s after begin()       1 s on, then 3 fast flashes
//   Waiting  no frames for STALE_MS (or yet)  slow blink
//   GoodFix  last GPS point kept, still fresh solid on
//   BadFix   frames arrive, no good fix       double blink
// On top of that, each GPS point gives a short flash (the LED flips for
// GPS_FLASH_MS), so you can see points arrive even while it is solid on.
//
// All times are millis() values; differences use unsigned arithmetic, so
// the ~49-day wrap of millis() does not break anything.

namespace led {

enum class State { Fault, Boot, Waiting, BadFix, GoodFix };

// Boot: solid on, then three flashes of FLASH_MS on / FLASH_MS off.
constexpr uint32_t BOOT_ON_MS = 1000;
constexpr uint32_t FLASH_MS = 100;
constexpr uint32_t BOOT_MS = BOOT_ON_MS + 3 * 2 * FLASH_MS;  // 1600

// Patterns repeat every PERIOD_MS.
constexpr uint32_t PERIOD_MS = 2000;
constexpr uint32_t SLOW_ON_MS = 1000;  // Waiting: 1 s on, 1 s off

// Frames come several times a second. None for this long: back to Waiting.
constexpr uint32_t STALE_MS = 3000;
// GPS points come only every few seconds. A good fix older than this
// no longer counts as "good now".
constexpr uint32_t FIX_FRESH_MS = 20000;

constexpr uint32_t GPS_FLASH_MS = 60;

class Status {
 public:
  void begin(uint32_t nowMs);  // starts the boot sequence
  void fault();                // init failed; stays until reset

  void onFrame(uint32_t nowMs);              // any frame from the backpack
  void onGps(uint32_t nowMs, bool goodFix);  // a GPS point, kept or not

  State state(uint32_t nowMs) const;
  bool ledOn(uint32_t nowMs) const;

 private:
  bool fault_ = false;
  uint32_t bootAtMs_ = 0;

  bool anyFrame_ = false;
  uint32_t lastFrameMs_ = 0;

  bool anyGps_ = false;
  bool lastGpsGood_ = false;
  uint32_t lastGpsMs_ = 0;
};

}  // namespace led
