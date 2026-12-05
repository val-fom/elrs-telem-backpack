// Minimal stand-ins for arduino-esp32 2.x APIs: compile-check only.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <string>
#include <algorithm>
#define F(x) x
#define PROGMEM
#define HIGH 1
#define LOW 0
#define OUTPUT 1
using std::min;
typedef const char *PGM_P;
class String {
 public:
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &x) : s(x) {}
  String(char c) : s(1, c) {}
  String(unsigned char v, unsigned char base = 10) : s(std::to_string(v)) {(void)base;}
  String(int v, unsigned char base = 10) : s(std::to_string(v)) {(void)base;}
  String(unsigned int v, unsigned char base = 10) : s(std::to_string(v)) {(void)base;}
  String(long v, unsigned char base = 10) : s(std::to_string(v)) {(void)base;}
  String(unsigned long v, unsigned char base = 10) : s(std::to_string(v)) {(void)base;}
  String(float v, unsigned int d = 2) : s(std::to_string(v)) {(void)d;}
  String(double v, unsigned int d = 2) : s(std::to_string(v)) {(void)d;}
  unsigned int length() const { return s.size(); }
  bool isEmpty() const { return s.empty(); }
  const char *c_str() const { return s.c_str(); }
  char operator[](unsigned int i) const { return s[i]; }
  String substring(unsigned int a, unsigned int b) const { return s.substr(a, b - a); }
  String substring(unsigned int a) const { return s.substr(a); }
  void trim() {}
  long toInt() const { return atol(s.c_str()); }
  bool startsWith(const String &p) const { return s.rfind(p.s, 0) == 0; }
  bool endsWith(const String &p) const { return s.size() >= p.s.size() && s.compare(s.size()-p.s.size(), p.s.size(), p.s) == 0; }
  int indexOf(char c) const { auto p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(const char *c) const { auto p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  void reserve(unsigned int n) { s.reserve(n); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char o) { s += o; return *this; }
  bool operator==(const String &o) const { return s == o.s; }
  const char *begin() const { return s.c_str(); }
  const char *end() const { return s.c_str() + s.size(); }
};
inline String operator+(const String &a, const String &b) { return a.s + b.s; }
inline String operator+(const String &a, const char *b) { return a.s + b; }
inline String operator+(const char *a, const String &b) { return std::string(a) + b.s; }
class Print { public:
  size_t print(const char *) { return 0; }
  size_t println(const char * = "") { return 0; }
  size_t printf(const char *, ...) { return 0; }
};
class HWCDC : public Print { public: void begin(unsigned long) {} int available() { return 0; } int read() { return -1; } };
extern HWCDC Serial;
uint32_t millis();
void delay(uint32_t);
void pinMode(int, int);
void digitalWrite(int, int);
struct EspClass { void restart(); };
extern EspClass ESP;
// FreeRTOS
typedef void *QueueHandle_t;
#define pdTRUE 1
QueueHandle_t xQueueCreate(int, size_t);
int xQueueSend(QueueHandle_t, const void *, int);
int xQueueReceive(QueueHandle_t, void *, int);
