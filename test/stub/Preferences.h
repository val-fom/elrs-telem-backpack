#pragma once
#include "Arduino.h"
struct Preferences { bool begin(const char *, bool) { return true; }
  String getString(const char *, const String &d) { return d; } size_t putString(const char *, const String &) { return 0; }
  bool getBool(const char *, bool d) { return d; } size_t putBool(const char *, bool) { return 0; }
  uint32_t getUInt(const char *, uint32_t d) { return d; } size_t putUInt(const char *, uint32_t) { return 0; } };
