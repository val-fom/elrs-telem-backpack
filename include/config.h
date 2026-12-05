#pragma once

// ---------------------------------------------------------------------------
// Defaults. Bind phrase, UID and demo mode can also be changed later on the
// web page (http://192.168.4.1/config) without reflashing.
// ---------------------------------------------------------------------------

// Same binding phrase as your ELRS TX / TX backpack (GX12 internal module).
// The receiver's Wi-Fi MAC is derived from it exactly like ELRS does:
//   md5("-DMY_BINDING_PHRASE=\"<phrase>\"")[0..5], first byte made even.
#define DEFAULT_BIND_PHRASE ""

// Alternative: the 6 UID bytes as shown by the ELRS web flasher / Lua,
// comma-separated decimals, e.g. "106,19,19,206,193,30". Used when the
// phrase is empty.
#define DEFAULT_UID ""

// Access point the phone joins to read the GeoJSON (no internet on it).
#define AP_SSID "ELRS-TLM"
#define AP_PASS "elrs-tlm-1"  // at least 8 characters

// The TX backpack talks ESP-NOW on Wi-Fi channel 1; the AP must use it too.
#define ESPNOW_CHANNEL 1

// Guru Maps re-download interval, in minutes (0.1 = every 6 s).
#define GURU_UPDATE_MIN "0.1"

// CSV log: one row per interval while telemetry is arriving.
#define LOG_INTERVAL_MS 500
// Stop logging when the filesystem is this full (percent).
#define LOG_MAX_FS_PCT 90

// Track: store a new point after moving at least this far (metres).
#define TRACK_MIN_MOVE_M 3.0f

// Onboard LED of the ESP32-C3 SuperMini (GPIO8, active low). -1 to disable.
#define LED_PIN 8
#define LED_ACTIVE_LOW 1

// Demo mode start point (synthetic flight when no radio is around).
#define DEMO_LAT 50.4501
#define DEMO_LON 30.5234
