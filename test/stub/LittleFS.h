#pragma once
#include "Arduino.h"
#define FILE_READ "r"
#define FILE_APPEND "a"
class File : public Print { public:
  operator bool() const { return true; }
  size_t size() { return 0; } void flush() {} void close() {}
  const char *name() { return ""; } File openNextFile() { return File(); }
};
struct LittleFSFS { bool begin(bool) { return true; } File open(const String &, const char * = FILE_READ) { return File(); }
  bool remove(const String &) { return true; } size_t usedBytes() { return 0; } size_t totalBytes() { return 1; } };
extern LittleFSFS LittleFS;
