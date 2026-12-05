#pragma once
#include <functional>
#include "Arduino.h"
#include "LittleFS.h"
enum HTTPMethod { HTTP_ANY, HTTP_GET, HTTP_POST };
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
class WebServer { public:
  explicit WebServer(int) {}
  typedef std::function<void(void)> THandlerFunction;
  void on(const char *, HTTPMethod, THandlerFunction) {}
  void onNotFound(THandlerFunction) {}
  void begin() {} void handleClient() {}
  void send(int, const char * = nullptr, const String & = String("")) {}
  void send_P(int, PGM_P, PGM_P) {}
  void sendHeader(const String &, const String &) {}
  void setContentLength(size_t) {}
  void sendContent(const char *) {}
  String arg(const char *) { return String(); }
  bool hasArg(const char *) { return false; }
  HTTPMethod method() { return HTTP_GET; }
  template <class T> size_t streamFile(T &, const String &) { return 0; }
};
