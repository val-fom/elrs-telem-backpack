// ESP32-C3 "telemetry backpack receiver" for ExpressLRS.
//
// The TX backpack inside the radio (e.g. RadioMaster GX12) forwards every CRSF
// telemetry frame over ESP-NOW when "Backpack > Telemetry = ESPNOW" is set in
// the ELRS Lua. Frames are sent to a MAC address derived from the bind phrase,
// so this board takes that MAC and simply listens.
//
// What it does with the frames:
//   * decodes GPS, battery, attitude, link stats, flight mode, baro, vario
//   * serves a live GeoJSON overlay for Guru Maps over its own Wi-Fi AP
//   * logs everything to CSV on LittleFS (one file per power-up)
//   * prints a readable summary on USB serial

#include <Arduino.h>
#include <LittleFS.h>
#include <MD5Builder.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_arduino_version.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <math.h>

#include "config.h"
#include "crsf.h"
#include "geojson.h"
#include "msp_v2.h"
#include "track.h"
#include "web_ui.h"

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

struct RxItem {
  uint32_t tMs;
  uint8_t mac[6];
  uint8_t len;
  uint8_t data[250];  // ESP-NOW max payload
};

struct Stats {
  uint32_t packets = 0;
  uint32_t mspErrors = 0;
  uint32_t crsfErrors = 0;
  uint32_t queueDrops = 0;
  uint32_t lastPacketMs = 0;
  uint32_t typeCount[256] = {0};
  uint32_t mspFuncCount[16] = {0};
  uint16_t mspFuncId[16] = {0};
  uint8_t lastSender[6] = {0};
  // packets/s, updated every second
  uint32_t windowStartMs = 0, windowPackets = 0;
  float packetsPerS = 0;
};

static QueueHandle_t rxQueue;
static crsf::Telemetry tel;
static Track track;
static Stats stats;
static WebServer server(80);
static Preferences prefs;

static uint8_t uid[6];
static bool demoMode = false;
static bool hexDump = false;

static File logFile;
static String logName;
static uint32_t logRows = 0;
static uint32_t lastLogMs = 0, lastFlushMs = 0;
static bool logStopped = false;

// ---------------------------------------------------------------------------
// UID / MAC
// ---------------------------------------------------------------------------

// Same derivation as the ELRS build scripts.
static void uidFromPhrase(const String &phrase, uint8_t out[6]) {
  MD5Builder md5;
  md5.begin();
  md5.add(String("-DMY_BINDING_PHRASE=\"") + phrase + "\"");
  md5.calculate();
  uint8_t h[16];
  md5.getBytes(h);
  memcpy(out, h, 6);
}

static bool uidFromList(const String &s, uint8_t out[6]) {
  int idx = 0, start = 0;
  for (int i = 0; i <= (int)s.length() && idx < 6; ++i) {
    if (i == (int)s.length() || s[i] == ',') {
      String part = s.substring(start, i);
      part.trim();
      if (part.isEmpty()) return false;
      const long v = part.toInt();
      if (v < 0 || v > 255) return false;
      out[idx++] = (uint8_t)v;
      start = i + 1;
    }
  }
  return idx == 6;
}

static String macToString(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2],
           m[3], m[4], m[5]);
  return String(b);
}

static void loadUid() {
  const String phrase = prefs.getString("phrase", DEFAULT_BIND_PHRASE);
  const String list = prefs.getString("uid", DEFAULT_UID);
  if (phrase.length()) {
    uidFromPhrase(phrase, uid);
    Serial.printf("UID from bind phrase\n");
  } else if (uidFromList(list, uid)) {
    Serial.printf("UID from list\n");
  } else {
    // Nothing configured: random-ish but stable, so the web UI still works.
    WiFi.macAddress(uid);
    Serial.printf("WARNING: no bind phrase/UID set, telemetry will not arrive. "
                  "Open http://192.168.4.1/config\n");
  }
  uid[0] &= ~0x01;  // must be unicast, as the backpack does
}

// ---------------------------------------------------------------------------
// ESP-NOW receive (Wi-Fi task context: just queue it)
// ---------------------------------------------------------------------------

static void enqueue(const uint8_t *mac, const uint8_t *data, int len) {
  if (len <= 0) return;
  RxItem item;
  item.tMs = millis();
  memcpy(item.mac, mac, 6);
  item.len = (uint8_t)min(len, (int)sizeof(item.data));
  memcpy(item.data, data, item.len);
  if (xQueueSend(rxQueue, &item, 0) != pdTRUE) stats.queueDrops++;
}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  enqueue(info->src_addr, data, len);
}
#else
static void onEspNowRecv(const uint8_t *mac, const uint8_t *data, int len) {
  enqueue(mac, data, len);
}
#endif

// ---------------------------------------------------------------------------
// Serial output
// ---------------------------------------------------------------------------

static void printFrame(uint8_t type) {
  static uint32_t lastPrint[256] = {0};
  const uint32_t now = millis();
  if (now - lastPrint[type] < 1000) return;  // at most 1 line/s per type
  lastPrint[type] = now;

  switch (type) {
    case crsf::GPS:
      Serial.printf("[GPS] %.7f, %.7f  alt %ld m  %.1f km/h  hdg %.0f  sats %u\n",
                    tel.gps.lat, tel.gps.lon, (long)tel.gps.altM,
                    tel.gps.speedKmh, tel.gps.headingDeg, tel.gps.sats);
      break;
    case crsf::BATTERY:
      Serial.printf("[BAT] %.2f V  %.1f A  %lu mAh  %u%%\n", tel.battery.voltage,
                    tel.battery.current, (unsigned long)tel.battery.usedMah,
                    tel.battery.remainingPct);
      break;
    case crsf::ATTITUDE:
      Serial.printf("[ATT] pitch %.1f  roll %.1f  yaw %.0f\n",
                    tel.attitude.pitchDeg, tel.attitude.rollDeg, tel.attitude.yawDeg);
      break;
    case crsf::LINK_STATS:
      Serial.printf("[LINK] up %d/%d dBm LQ %u SNR %d | down %d dBm LQ %u  mode %u pwr %u\n",
                    tel.link.upRssi1, tel.link.upRssi2, tel.link.upLq,
                    tel.link.upSnr, tel.link.downRssi, tel.link.downLq,
                    tel.link.rfMode, tel.link.upTxPowerIdx);
      break;
    case crsf::FLIGHT_MODE:
      Serial.printf("[MODE] %s\n", tel.flightMode);
      break;
    case crsf::BARO_ALT:
      Serial.printf("[BARO] %.1f m\n", tel.baroAltM);
      break;
    case crsf::VARIO:
      Serial.printf("[VARIO] %.2f m/s\n", tel.varioMs);
      break;
    default:
      Serial.printf("[CRSF 0x%02X] %s\n", type, crsf::typeName(type));
  }
}

// ---------------------------------------------------------------------------
// Packet processing (shared by radio and demo mode)
// ---------------------------------------------------------------------------

static void countMspFunction(uint16_t fn) {
  for (int i = 0; i < 16; ++i) {
    if (stats.mspFuncCount[i] && stats.mspFuncId[i] == fn) {
      stats.mspFuncCount[i]++;
      return;
    }
  }
  for (int i = 0; i < 16; ++i) {
    if (!stats.mspFuncCount[i]) {
      stats.mspFuncId[i] = fn;
      stats.mspFuncCount[i] = 1;
      return;
    }
  }
}

static void processDatagram(const uint8_t *data, size_t len, uint32_t tMs) {
  stats.packets++;
  stats.windowPackets++;
  stats.lastPacketMs = tMs;

  if (hexDump) {
    Serial.printf("RX %u:", (unsigned)len);
    for (size_t i = 0; i < len; ++i) Serial.printf(" %02X", data[i]);
    Serial.println();
  }

  msp::Frame f;
  const msp::ParseResult pr = msp::parse(data, len, f);
  if (pr != msp::ParseResult::Ok) {
    stats.mspErrors++;
    if (hexDump) Serial.printf("  MSP %s\n", msp::resultName(pr));
    return;
  }
  countMspFunction(f.function);
  if (f.function != msp::ELRS_BACKPACK_CRSF_TLM) return;

  uint8_t type = 0;
  const crsf::DecodeResult dr = crsf::decode(f.payload, f.size, tMs, tel, &type);
  stats.typeCount[type]++;
  if (dr == crsf::DecodeResult::Ok) {
    if (type == crsf::GPS) track.add(tel.gps, tMs, TRACK_MIN_MOVE_M);
    printFrame(type);
  } else if (dr == crsf::DecodeResult::Unknown) {
    printFrame(type);
  } else {
    stats.crsfErrors++;
    if (hexDump) Serial.printf("  CRSF %s\n", crsf::decodeResultName(dr));
  }
}

// ---------------------------------------------------------------------------
// Demo mode: synthetic flight wrapped exactly like the backpack sends it
// ---------------------------------------------------------------------------

static void putBe16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
static void putBe32(uint8_t *p, int32_t v) {
  p[0] = (uint32_t)v >> 24; p[1] = (uint32_t)v >> 16; p[2] = (uint32_t)v >> 8; p[3] = v;
}

static void injectCrsf(uint8_t type, const uint8_t *pl, uint8_t n) {
  uint8_t cf[64], mf[96];
  const size_t cl = crsf::build(type, pl, n, cf, sizeof(cf));
  const size_t ml = msp::build(msp::ELRS_BACKPACK_CRSF_TLM, cf, cl, mf, sizeof(mf));
  if (ml) processDatagram(mf, ml, millis());
}

static void demoTick() {
  static uint32_t last = 0, n = 0;
  const uint32_t now = millis();
  if (now - last < 200) return;
  last = now;
  ++n;

  // A slow loop of ~400 m around the demo point at ~40 km/h.
  const float a = n * 0.005f;
  const double lat = DEMO_LAT + 0.0018 * sin(a);
  const double lon = DEMO_LON + 0.0028 * sin(2 * a) / 2;
  uint8_t g[15];
  putBe32(g, (int32_t)lround(lat * 1e7));
  putBe32(g + 4, (int32_t)lround(lon * 1e7));
  putBe16(g + 8, 400);
  putBe16(g + 10, (uint16_t)(fmodf(a * 57.3f, 360.0f) * 100));
  putBe16(g + 12, (uint16_t)(1000 + 180 + (int)(20 * sin(a * 3))));
  g[14] = 12;
  injectCrsf(crsf::GPS, g, 15);

  if (n % 5 == 0) {
    uint8_t b[8];
    const uint16_t dv = (uint16_t)(168 - (n / 50) % 30);
    putBe16(b, dv);
    putBe16(b + 2, 85);
    const uint32_t mah = n / 2;
    b[4] = mah >> 16; b[5] = mah >> 8; b[6] = mah;
    b[7] = (uint8_t)(100 - (n / 30) % 100);
    injectCrsf(crsf::BATTERY, b, 8);

    uint8_t l[10] = {62, 65, 100, 8, 0, 7, 3, 70, 100, 6};
    injectCrsf(crsf::LINK_STATS, l, 10);

    const char *mode = "ACRO";
    injectCrsf(crsf::FLIGHT_MODE, (const uint8_t *)mode, 5);
  }
  uint8_t att[6];
  putBe16(att, (uint16_t)(int16_t)(-3000));
  putBe16(att + 2, (uint16_t)(int16_t)(2000 * sin(a * 5)));
  putBe16(att + 4, (uint16_t)(int16_t)(10000 * fmodf(a, 3.14f)));
  injectCrsf(crsf::ATTITUDE, att, 6);
}

// ---------------------------------------------------------------------------
// CSV log
// ---------------------------------------------------------------------------

static const char LOG_HEADER[] =
    "ms,lat,lon,gps_alt_m,speed_kmh,heading,sats,gps_age_ms,"
    "vbat,current_a,used_mah,bat_pct,pitch,roll,yaw,baro_alt_m,vario_ms,mode,"
    "up_rssi1,up_rssi2,up_lq,up_snr,down_rssi,down_lq,down_snr,rf_mode,tx_power\n";

static void openLog() {
  uint32_t session = prefs.getUInt("session", 0) + 1;
  prefs.putUInt("session", session);
  char name[24];
  snprintf(name, sizeof(name), "/log_%04lu.csv", (unsigned long)session);
  logName = name;
  // The file is created on the first row, so power-ups without telemetry
  // leave no empty files behind.
}

static void writeLogRow(uint32_t now) {
  if (logStopped) return;
  if (LittleFS.usedBytes() * 100 >= LittleFS.totalBytes() * LOG_MAX_FS_PCT) {
    logStopped = true;
    if (logFile) logFile.close();
    Serial.println("Log stopped: filesystem full. Download and delete old logs.");
    return;
  }
  if (!logFile) {
    logFile = LittleFS.open(logName, FILE_APPEND);
    if (!logFile) {
      logStopped = true;
      Serial.println("Log stopped: cannot open file");
      return;
    }
    if (logFile.size() == 0) logFile.print(LOG_HEADER);
  }
  const long gpsAge = tel.tGps ? (long)(now - tel.tGps) : -1;
  logFile.printf(
      "%lu,%.7f,%.7f,%ld,%.1f,%.1f,%u,%ld,%.2f,%.1f,%lu,%u,%.1f,%.1f,%.1f,%.1f,"
      "%.2f,%s,%d,%d,%u,%d,%d,%u,%d,%u,%u\n",
      (unsigned long)now, tel.gps.lat, tel.gps.lon, (long)tel.gps.altM,
      tel.gps.speedKmh, tel.gps.headingDeg, tel.gps.sats, gpsAge,
      tel.battery.voltage, tel.battery.current,
      (unsigned long)tel.battery.usedMah, tel.battery.remainingPct,
      tel.attitude.pitchDeg, tel.attitude.rollDeg, tel.attitude.yawDeg,
      tel.baroAltM, tel.varioMs, tel.flightMode, tel.link.upRssi1,
      tel.link.upRssi2, tel.link.upLq, tel.link.upSnr, tel.link.downRssi,
      tel.link.downLq, tel.link.downSnr, tel.link.rfMode,
      tel.link.upTxPowerIdx);
  logRows++;
}

static void logTick() {
  const uint32_t now = millis();
  const bool linkAlive = stats.lastPacketMs && now - stats.lastPacketMs < 2000;
  if (linkAlive && now - lastLogMs >= LOG_INTERVAL_MS) {
    lastLogMs = now;
    writeLogRow(now);
  }
  if (logFile && now - lastFlushMs > 5000) {
    lastFlushMs = now;
    logFile.flush();
  }
}

// ---------------------------------------------------------------------------
// Web server
// ---------------------------------------------------------------------------

static void emitChunk(const char *s, void *) { server.sendContent(s); }

static String ageJson(uint32_t t, uint32_t now) {
  return t ? String(now - t) : String("null");
}

static void handleState() {
  const uint32_t now = millis();
  String j;
  j.reserve(2048);
  j += "{\"uptime_s\":" + String(now / 1000.0f, 1);
  j += ",\"demo\":" + String(demoMode ? "true" : "false");
  j += ",\"uid\":\"" + macToString(uid) + "\"";
  j += ",\"packets\":" + String(stats.packets);
  j += ",\"packets_per_s\":" + String(stats.packetsPerS, 1);
  j += ",\"last_packet_age_ms\":" + ageJson(stats.lastPacketMs, now);
  j += ",\"last_sender\":\"" + macToString(stats.lastSender) + "\"";
  j += ",\"msp_errors\":" + String(stats.mspErrors);
  j += ",\"crsf_errors\":" + String(stats.crsfErrors);
  j += ",\"queue_drops\":" + String(stats.queueDrops);

  j += ",\"gps\":{\"seen\":" + String(tel.tGps ? "true" : "false");
  j += ",\"lat\":" + String(tel.gps.lat, 7) + ",\"lon\":" + String(tel.gps.lon, 7);
  j += ",\"alt_m\":" + String(tel.gps.altM) + ",\"speed_kmh\":" + String(tel.gps.speedKmh, 1);
  j += ",\"heading\":" + String(tel.gps.headingDeg, 1) + ",\"sats\":" + String(tel.gps.sats);
  j += ",\"age_ms\":" + ageJson(tel.tGps, now) + "}";

  j += ",\"battery\":{\"v\":" + String(tel.battery.voltage, 2);
  j += ",\"a\":" + String(tel.battery.current, 1);
  j += ",\"mah\":" + String(tel.battery.usedMah);
  j += ",\"pct\":" + String(tel.battery.remainingPct);
  j += ",\"age_ms\":" + ageJson(tel.tBattery, now) + "}";

  j += ",\"attitude\":{\"pitch\":" + String(tel.attitude.pitchDeg, 1);
  j += ",\"roll\":" + String(tel.attitude.rollDeg, 1);
  j += ",\"yaw\":" + String(tel.attitude.yawDeg, 1) + "}";
  j += ",\"baro_alt_m\":" + String(tel.baroAltM, 1);
  j += ",\"vario_ms\":" + String(tel.varioMs, 2);
  j += ",\"mode\":\"" + String(tel.flightMode) + "\"";

  j += ",\"link\":{\"up_rssi1\":" + String(tel.link.upRssi1);
  j += ",\"up_rssi2\":" + String(tel.link.upRssi2);
  // int8_t would hit String(char), so cast SNR to int.
  j += ",\"up_lq\":" + String(tel.link.upLq) + ",\"up_snr\":" + String((int)tel.link.upSnr);
  j += ",\"down_rssi\":" + String(tel.link.downRssi);
  j += ",\"down_lq\":" + String(tel.link.downLq);
  j += ",\"rf_mode\":" + String(tel.link.rfMode);
  j += ",\"tx_power\":" + String(tel.link.upTxPowerIdx);
  j += ",\"age_ms\":" + ageJson(tel.tLink, now) + "}";

  j += ",\"frame_types\":{";
  bool first = true;
  for (int i = 0; i < 256; ++i) {
    if (!stats.typeCount[i]) continue;
    char k[40];
    snprintf(k, sizeof(k), "%s\"0x%02X %s\":%lu", first ? "" : ",", i,
             crsf::typeName(i), (unsigned long)stats.typeCount[i]);
    j += k;
    first = false;
  }
  j += "},\"msp_functions\":{";
  first = true;
  for (int i = 0; i < 16; ++i) {
    if (!stats.mspFuncCount[i]) continue;
    char k[32];
    snprintf(k, sizeof(k), "%s\"0x%04X\":%lu", first ? "" : ",",
             stats.mspFuncId[i], (unsigned long)stats.mspFuncCount[i]);
    j += k;
    first = false;
  }
  j += "}";

  j += ",\"track_points\":" + String(track.size());
  j += ",\"log_file\":\"" + (logStopped ? String("stopped") : logName) + "\"";
  j += ",\"log_rows\":" + String(logRows);
  j += ",\"fs_used_kb\":" + String(LittleFS.usedBytes() / 1024);
  j += ",\"fs_total_kb\":" + String(LittleFS.totalBytes() / 1024);
  j += "}";

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

static void handleGeoJson() {
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/geo+json", "");
  writeLiveGeoJson(tel, track, millis(), emitChunk, nullptr);
  server.sendContent("");  // end of chunked response
}

static void handleGuruMs() {
  const String url = "http://" + WiFi.softAPIP().toString() + "/live.geojson";
  String x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
             "<customMapSource overlay=\"true\">\n"
             "  <name>ELRS drone (live)</name>\n"
             "  <geojson url=\"" + url + "\" updateInterval=\"" GURU_UPDATE_MIN "\"/>\n"
             "</customMapSource>\n";
  server.sendHeader("Content-Disposition", "attachment; filename=\"elrs-live.ms\"");
  server.send(200, "application/octet-stream", x);
}

static bool safeLogName(const String &n) {
  return n.startsWith("log_") && n.endsWith(".csv") && n.indexOf('/') < 0 &&
         n.indexOf("..") < 0;
}

static void handleLogs() {
  String h = F("<!doctype html><meta name=viewport content='width=device-width'>"
               "<body style='font:15px system-ui;background:#111;color:#eee'>"
               "<h3>Logs</h3><p><a style='color:#6cf' href='/'>&larr; back</a></p><ul>");
  File dir = LittleFS.open("/");
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name();
    if (n.startsWith("/")) n = n.substring(1);
    if (!safeLogName(n)) continue;
    h += "<li>" + n + " (" + String(f.size() / 1024.0f, 1) + " KB) "
         "<a style='color:#6cf' href='/logs/get?f=" + n + "'>download</a> "
         "<a style='color:#f66' href='/logs/delete?f=" + n +
         "' onclick=\"return confirm('Delete " + n + "?')\">delete</a>";
    if ("/" + n == logName) h += " <b>(current)</b>";
    h += "</li>";
  }
  h += F("</ul></body>");
  server.send(200, "text/html", h);
}

static void handleLogGet() {
  const String n = server.arg("f");
  if (!safeLogName(n)) return server.send(400, "text/plain", "bad name");
  if (logFile && "/" + n == logName) logFile.flush();
  File f = LittleFS.open("/" + n, FILE_READ);
  if (!f) return server.send(404, "text/plain", "not found");
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + n + "\"");
  server.streamFile(f, "text/csv");
  f.close();
}

static void handleLogDelete() {
  const String n = server.arg("f");
  if (!safeLogName(n)) return server.send(400, "text/plain", "bad name");
  if (logFile && "/" + n == logName) logFile.close();
  LittleFS.remove("/" + n);
  logStopped = false;
  server.sendHeader("Location", "/logs");
  server.send(303);
}

static String htmlEscape(const String &s) {
  String o;
  for (char c : s) {
    if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else if (c == '&') o += "&amp;";
    else o += c;
  }
  return o;
}

static void handleConfig() {
  if (server.method() == HTTP_POST) {
    prefs.putString("phrase", server.arg("phrase"));
    prefs.putString("uid", server.arg("uid"));
    prefs.putBool("demo", server.hasArg("demo"));
    server.send(200, "text/html",
                "<meta http-equiv=refresh content='4;url=/'>Saved. Restarting...");
    delay(300);
    ESP.restart();
    return;
  }
  String h = F("<!doctype html><meta name=viewport content='width=device-width'>"
               "<body style='font:15px system-ui;background:#111;color:#eee;padding:10px'>"
               "<h3>Config</h3><form method=post>"
               "<p>ELRS bind phrase<br><input name=phrase style='width:100%' value=\"");
  h += htmlEscape(prefs.getString("phrase", DEFAULT_BIND_PHRASE));
  h += F("\"></p><p>or UID bytes (e.g. 106,19,19,206,193,30), used if phrase is empty<br>"
         "<input name=uid style='width:100%' value=\"");
  h += htmlEscape(prefs.getString("uid", DEFAULT_UID));
  h += F("\"></p><p><label><input type=checkbox name=demo");
  if (demoMode) h += F(" checked");
  h += F("> Demo mode (synthetic flight, no radio needed)</label></p>"
         "<p><button>Save &amp; restart</button></p></form>"
         "<p>Current receive MAC (UID): ");
  h += macToString(uid);
  h += F("</p><p><a style='color:#6cf' href='/'>&larr; back</a></p></body>");
  server.send(200, "text/html", h);
}

static void setupWeb() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/live.geojson", HTTP_GET, handleGeoJson);
  server.on("/gurumaps.ms", HTTP_GET, handleGuruMs);
  server.on("/track/clear", HTTP_ANY, [] {
    track.clear();
    server.send(200, "text/plain", "ok");
  });
  server.on("/logs", HTTP_GET, handleLogs);
  server.on("/logs/get", HTTP_GET, handleLogGet);
  server.on("/logs/delete", HTTP_GET, handleLogDelete);
  server.on("/config", HTTP_ANY, handleConfig);
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------

static void led(bool on) {
#if LED_PIN >= 0
  digitalWrite(LED_PIN, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW);
#endif
}

static void printStatus() {
  Serial.printf("UID/MAC %s  packets %lu (%.1f/s)  msp_err %lu  crsf_err %lu  drops %lu  "
                "track %u  log %s rows %lu  demo %d\n",
                macToString(uid).c_str(), (unsigned long)stats.packets,
                stats.packetsPerS, (unsigned long)stats.mspErrors,
                (unsigned long)stats.crsfErrors, (unsigned long)stats.queueDrops,
                (unsigned)track.size(), logName.c_str(), (unsigned long)logRows,
                demoMode);
}

void setup() {
  Serial.begin(115200);
  delay(1500);  // give USB CDC time to enumerate
  Serial.println("\nELRS telemetry backpack receiver");

#if LED_PIN >= 0
  pinMode(LED_PIN, OUTPUT);
  led(false);
#endif

  prefs.begin("tlm", false);
  demoMode = prefs.getBool("demo", false);

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");
  openLog();

  rxQueue = xQueueCreate(24, sizeof(RxItem));

  WiFi.mode(WIFI_AP_STA);
  loadUid();
  if (esp_wifi_set_mac(WIFI_IF_STA, uid) != ESP_OK) {
    Serial.println("esp_wifi_set_mac failed");
  }
  WiFi.softAP(AP_SSID, AP_PASS, ESPNOW_CHANNEL);
  esp_wifi_set_ps(WIFI_PS_NONE);

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(onEspNowRecv);
  } else {
    Serial.println("esp_now_init failed");
  }

  setupWeb();

  Serial.printf("Receive MAC (UID): %s\n", macToString(uid).c_str());
  Serial.printf("AP \"%s\" / \"%s\"  ->  http://%s/\n", AP_SSID, AP_PASS,
                WiFi.softAPIP().toString().c_str());
  Serial.printf("Log file: %s   Demo mode: %s\n", logName.c_str(), demoMode ? "on" : "off");
  Serial.println("Serial keys: s = status, h = toggle hex dump");
}

void loop() {
  RxItem item;
  while (xQueueReceive(rxQueue, &item, 0) == pdTRUE) {
    memcpy(stats.lastSender, item.mac, 6);
    processDatagram(item.data, item.len, item.tMs);
  }
  if (demoMode) demoTick();

  const uint32_t now = millis();
  if (now - stats.windowStartMs >= 1000) {
    stats.packetsPerS = stats.windowPackets * 1000.0f / (now - stats.windowStartMs);
    stats.windowPackets = 0;
    stats.windowStartMs = now;
  }

  // LED: on while packets are arriving.
  led(stats.lastPacketMs && now - stats.lastPacketMs < 300);

  logTick();
  server.handleClient();

  if (Serial.available()) {
    const int c = Serial.read();
    if (c == 's') printStatus();
    if (c == 'h') {
      hexDump = !hexDump;
      Serial.printf("hex dump %s\n", hexDump ? "on" : "off");
    }
  }
}
