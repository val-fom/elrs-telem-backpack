// Host tests for geojson.h / geojson.cpp. Run: make -C test/host
#include <string.h>

#include <string>

#include "check.h"
#include "geojson.h"

// Collects what stream() writes, and counts the pieces.
struct Sink {
  std::string text;
  int pieces = 0;
  size_t biggest = 0;
};
static void collect(void* ctx, const char* s, size_t n) {
  Sink* sink = static_cast<Sink*>(ctx);
  sink->text.append(s, n);
  ++sink->pieces;
  if (n > sink->biggest) sink->biggest = n;
}

// Brackets and braces must pair up, outside of strings.
static bool balanced(const std::string& s) {
  int depth = 0;
  bool inString = false;
  for (char c : s) {
    if (c == '"') inString = !inString;
    if (inString) continue;
    if (c == '{' || c == '[') ++depth;
    if (c == '}' || c == ']') --depth;
    if (depth < 0) return false;
  }
  return depth == 0 && !inString;
}

static void testStream() {
  track::LastFix fix;
  trail::Trail t;

  // Nothing yet: same answer as build().
  Sink a;
  geojson::stream(fix, t, 1000, collect, &a);
  CHECK(a.text == "{\"type\":\"FeatureCollection\",\"features\":[]}");

  // One trail point is not a line yet: only the point.
  crsf::Gps g = {};
  g.lat = 12.0;
  g.lon = 23.0;
  g.sats = 9;
  track::update(fix, g, 0);
  t.add(12.0, 23.0);
  Sink b;
  geojson::stream(fix, t, 1000, collect, &b);
  CHECK(b.text.find("LineString") == std::string::npos);
  CHECK(b.text.find("\"coordinates\":[23.0000000,12.0000000]") !=
        std::string::npos);
  CHECK(balanced(b.text));

  // Three points: a yellow line first (drawn below), the point after it,
  // coordinates [lon, lat], oldest first.
  t.add(12.001, 23.0);
  t.add(12.002, 23.0);
  Sink c;
  geojson::stream(fix, t, 1000, collect, &c);
  const size_t line = c.text.find("\"type\":\"LineString\"");
  const size_t point = c.text.find("\"type\":\"Point\"");
  CHECK(line != std::string::npos && point != std::string::npos);
  CHECK(line < point);
  CHECK(c.text.find("\"stroke\":\"#FFD600\",\"stroke-width\":2") !=
        std::string::npos);
  CHECK(c.text.find("\"coordinates\":[[23.0000000,12.0000000],"
                    "[23.0000000,12.0010000],[23.0000000,12.0020000]]") !=
        std::string::npos);
  CHECK(c.text.find("}},{") != std::string::npos);  // two features, one comma
  CHECK(balanced(c.text));

  // A full trail: ~15 KB, handed out in pieces of at most CHUNK bytes.
  t.clear();
  for (size_t i = 0; i < trail::CAPACITY; ++i) t.add(12.0 + i * 0.001, 23.0);
  Sink d;
  geojson::stream(fix, t, 1000, collect, &d);
  CHECK(d.text.size() > 10000);
  CHECK(d.pieces > 1);
  CHECK(d.biggest <= geojson::CHUNK);
  CHECK(balanced(d.text));
  CHECK(d.text.compare(d.text.size() - 2, 2, "]}") == 0);
}

int main() {
  testStream();

  char buf[400];

  // No fix yet: valid GeoJSON with no features.
  track::LastFix fix;
  size_t n = geojson::build(fix, 5000, buf, sizeof(buf));
  CHECK(n == strlen(buf));
  CHECK(strcmp(buf, "{\"type\":\"FeatureCollection\",\"features\":[]}") == 0);

  // With a fix: [lon, lat] order, age in seconds.
  crsf::Gps g = {};
  g.lat = 50.1234567;
  g.lon = 30.7654321;
  g.sats = 12;
  g.altM = 180;
  g.speedKmh = 3.5f;
  CHECK(track::update(fix, g, 10000));
  n = geojson::build(fix, 17500, buf, sizeof(buf));
  CHECK(n > 0 && n == strlen(buf));
  CHECK(strstr(buf, "\"coordinates\":[30.7654321,50.1234567]") != nullptr);
  CHECK(strstr(buf, "\"age\":7") != nullptr);
  CHECK(strstr(buf, "\"sats\":12") != nullptr);
  CHECK(strstr(buf, "\"alt\":180") != nullptr);
  CHECK(strstr(buf, "\"speed\":3.5") != nullptr);
  CHECK(strstr(buf, "FPV (7s ago)") != nullptr);

  // Southern/western hemispheres keep their minus signs.
  g.lat = -33.8;
  g.lon = -70.6;
  CHECK(track::update(fix, g, 20000));
  geojson::build(fix, 20000, buf, sizeof(buf));
  CHECK(strstr(buf, "[-70.6000000,-33.8000000]") != nullptr);

  // millis() wrapping around must not give a huge age.
  fix.atMs = 0xFFFFFC18u;  // 1000 ms before the wrap
  geojson::build(fix, 1000, buf, sizeof(buf));
  CHECK(strstr(buf, "\"age\":2") != nullptr);

  // Too small a buffer: returns 0 and leaves an empty string.
  CHECK(geojson::build(fix, 1000, buf, 20) == 0);
  CHECK(buf[0] == '\0');
  CHECK(geojson::build(fix, 1000, buf, 0) == 0);

  return finish();
}
