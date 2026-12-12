#include "geojson.h"

#include <stdio.h>
#include <string.h>

namespace geojson {

namespace {

constexpr char HEAD[] = "{\"type\":\"FeatureCollection\",\"features\":[";
constexpr char TAIL[] = "]}";

// Writes the point Feature (no collection around it) into `out`.
// Returns its length, or 0 if it does not fit.
size_t pointFeature(const track::LastFix& fix, uint32_t nowMs, char* out,
                    size_t cap) {
  const uint32_t ageS = (nowMs - fix.atMs) / 1000;  // wraps correctly
  const int n = snprintf(
      out, cap,
      "{\"type\":\"Feature\","
      "\"geometry\":{\"type\":\"Point\",\"coordinates\":[%.7f,%.7f]},"
      "\"properties\":{\"name\":\"FPV (%lus ago)\","
      "\"age\":%lu,\"sats\":%u,\"alt\":%ld,\"speed\":%.1f}}",
      fix.gps.lon, fix.gps.lat, (unsigned long)ageS, (unsigned long)ageS,
      (unsigned)fix.gps.sats, (long)fix.gps.altM, (double)fix.gps.speedKmh);
  if (n < 0 || (size_t)n >= cap) return 0;
  return (size_t)n;
}

// Collects small pieces of text and passes them on in chunks of CHUNK bytes,
// so the web server sends a few big packets instead of many tiny ones.
class Out {
 public:
  Out(Write write, void* ctx) : write_(write), ctx_(ctx) {}

  void put(const char* s, size_t len) {
    while (len > 0) {
      size_t room = CHUNK - used_;
      size_t n = len < room ? len : room;
      memcpy(buf_ + used_, s, n);
      used_ += n;
      s += n;
      len -= n;
      if (used_ == CHUNK) flush();
    }
  }
  void put(const char* s) {
    put(s, strlen(s));
  }

  void flush() {
    if (used_ > 0) write_(ctx_, buf_, used_);
    used_ = 0;
  }

 private:
  Write write_;
  void* ctx_;
  char buf_[CHUNK];
  size_t used_ = 0;
};

}  // namespace

size_t build(const track::LastFix& fix, uint32_t nowMs, char* out, size_t cap) {
  if (cap == 0) return 0;
  out[0] = '\0';

  // HEAD + feature + TAIL, each part checked against the space left.
  const size_t head = sizeof(HEAD) - 1, tail = sizeof(TAIL) - 1;
  if (cap < head + tail + 1) return 0;
  memcpy(out, HEAD, head);
  size_t n = head;
  if (fix.valid) {
    const size_t f = pointFeature(fix, nowMs, out + n, cap - n - tail);
    if (f == 0) {
      out[0] = '\0';
      return 0;
    }
    n += f;
  }
  memcpy(out + n, TAIL, tail + 1);  // + 1: the NUL
  return n + tail;
}

void stream(const track::LastFix& fix, const trail::Trail& trail,
            uint32_t nowMs, Write write, void* ctx) {
  Out out(write, ctx);
  out.put(HEAD);

  char tmp[256];  // the longest piece, the point feature, is ~210 bytes
  bool first = true;

  if (trail.size() >= 2) {  // a line needs at least two points
    snprintf(tmp, sizeof(tmp),
             "{\"type\":\"Feature\",\"properties\":{\"name\":\"FPV trail\","
             "\"stroke\":\"%s\",\"stroke-width\":%d},"
             "\"geometry\":{\"type\":\"LineString\",\"coordinates\":[",
             TRAIL_COLOR, TRAIL_WIDTH);
    out.put(tmp);
    for (size_t i = 0; i < trail.size(); ++i) {
      const trail::Point p = trail.at(i);
      const int n = snprintf(tmp, sizeof(tmp), "%s[%.7f,%.7f]",
                             i == 0 ? "" : ",", p.lon, p.lat);
      out.put(tmp, (size_t)n);
    }
    out.put("]}}");
    first = false;
  }

  if (fix.valid) {
    if (!first) out.put(",");
    const size_t n = pointFeature(fix, nowMs, tmp, sizeof(tmp));
    out.put(tmp, n);
  }

  out.put(TAIL);
  out.flush();
}

}  // namespace geojson
