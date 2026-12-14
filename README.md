# elrs-telem-backpack

ESP32-C3 receiver for ExpressLRS TX-backpack telemetry over ESP-NOW: live GPS overlay for Guru Maps and CSV logging.

Built step by step, one small pull request per idea. Current step: **last known position on the phone** — the board listens to the backpack of a RadioMaster radio, keeps the last trustworthy GPS position, and serves it as GeoJSON over its own Wi-Fi network.

## How it works

```
GX12 radio ── ELRS TX module ── backpack ── ESP-NOW (Wi-Fi, channel 1) ──▶ this board
                                                                         │
   MSP v2 frame  ──▶  CRSF telemetry frame  ──▶  GPS: lat, lon, speed, heading, altitude, satellites
                                                                         │
                          last good fix (6+ satellites) ──▶ GeoJSON ──▶ Wi-Fi "fpv-tracker" ──▶ phone (Guru Maps)
```

The board puts its Wi-Fi radio into *promiscuous* mode and hears every frame on channel 1. It keeps only ESP-NOW frames that carry a valid MSP frame, and locks onto the first destination address it sees (the backpack's bind UID). So it needs neither the bind phrase nor your Wi-Fi password.

A fix is kept only with at least 6 satellites and coordinates in range, so garbage from a cold GPS module never reaches the map. When the drone is switched off or the link is lost, the last good position stays, and its age keeps growing.

**Radio setup (once):** ELRS Lua script → *Backpack* → *Telemetry* = **ESPNOW**. Tested with ExpressLRS 3.5.2 and backpack firmware 1.5.1.

## Getting started

### 1. Install the tools (once)

- **VS Code** + the **PlatformIO IDE** extension (Extensions → search "PlatformIO IDE" → Install, then restart VS Code). It downloads the ESP32 toolchain itself on the first build.
  Command-line alternative: `pip install platformio`.
- **macOS:** command-line compiler and `make` for host tests: `xcode-select --install`.

### 2. Build and flash the board

```bash
git clone https://github.com/val-fom/elrs-telem-backpack
cd elrs-telem-backpack
pio run                 # build (first run downloads ~300 MB of tools)
pio run -t upload       # flash over USB
pio device monitor      # serial output, Ctrl+C to exit
```

In VS Code the same actions are the ✓ (Build), → (Upload) and 🔌 (Monitor) buttons in the bottom status bar.

Expected result: the blue LED plays the boot pattern (see [LED states](#led-states)), and the monitor shows

```
elrs-telem-backpack: hello
Chip: ESP32-C3 rev ...
Flash: 4096 KB, free heap: ...
Wi-Fi AP up, GeoJSON at http://192.168.4.1/
Listening for the backpack on channel 1...
alive, uptime 2 s, frames 0, dropped 0
```

Switch the radio on. Within a second or two the board locks on and the status line starts to grow:

```
alive, uptime 8 s, frames 31, dropped 0, backpack XX:XX:XX:XX:XX:XX
LIVE GPS: lat 50.4501234 lon 30.5234000, 0.0 km/h, hdg 0.0, alt 120 m, 9 sats
```

- `frames` counts accepted MSP frames (about 4–5 per second); `dropped` must stay 0.
- A GPS frame comes every few seconds, between other telemetry types that are ignored for now.
- **Trust a position only with enough satellites.** With 0 satellites the GPS module sends garbage. It is printed, but marked `[ignored]`; a position with 6 or more satellites is marked `[kept]` and becomes the last known position.
- Heading is unreliable at a standstill (it jumps around at ~0 km/h), so it is not served.
- If `frames` stays 0 with the radio on: check *Telemetry = ESPNOW*, and that the radio and the backpack are powered.

#### LED states

The blue LED on the board shows what is happening right now, so the box can be checked without a laptop:

| State | When | LED |
|---|---|---|
| Boot | after power-on / reset | on during start-up, then on for 1 s and 3 fast flashes |
| Waiting | no frames from the backpack for 3 s (radio off, out of range) | slow blink: 1 s on, 1 s off |
| No good fix | frames arrive, but the last GPS point had fewer than 6 satellites, or the last good one is older than 20 s | double blink every 2 s |
| Good fix | the last GPS point was kept (6+ satellites) | solid on |
| GPS point | on top of the states above, for each GPS point | a short flash (a short gap when solid on) |
| Fault | the radio could not be set up for listening | fast blink, 5 times a second |

The board keeps the last good position even when the LED goes back to *Waiting*: the LED shows the current state, the map shows the last known position.

**Known limit:** the board locks onto the *first* backpack it hears. If another pilot's radio is on nearby at that moment, reset the board with only your radio on.

**If upload fails** ("No serial data received", port not found): hold **BOOT**, tap **RESET**, release **BOOT**, then upload again. After flashing, tap RESET once. Use a USB cable that carries data, not only power.

### 3. See the position on a phone

The board creates its own Wi-Fi network:

| | |
|---|---|
| Network | `fpv-tracker` |
| Password | `fpv-tracker` (change it in `src/ap_server.cpp` before flying near others) |
| Address | `http://192.168.4.1/` |

Join the network on the phone and open the address in a browser. The answer is one GeoJSON `FeatureCollection`:

```json
{"type":"FeatureCollection","features":[{"type":"Feature",
 "geometry":{"type":"Point","coordinates":[30.5234000,50.4501234]},
 "properties":{"name":"FPV (3s ago)","age":3,"sats":15,"alt":184,"speed":0.1}}]}
```

- Before the first good fix the list of `features` is empty.
- Once the drone has moved, a second feature comes first: the **trail**, a `LineString` through every kept position (6+ satellites), oldest first. Guru Maps draws it as a thin yellow line: the colour and width come from the MapCSS `<style>` in `guru-maps/fpv-tracker.ms`, because Guru Maps ignores style properties inside GeoJSON (its default for lines is a 3 pt blue line). Points closer than 3 m to the previous one are skipped, so GPS noise on a standing drone does not draw a knot. The trail holds the last 1000 points (about 16 KB of RAM) and starts empty after a reset.
- Coordinates are `[longitude, latitude]` (GeoJSON order).
- `age` is the seconds since that fix arrived; with the drone off it keeps growing while the point stays put.
- The phone has no internet while it is on this network, so download the offline map in advance.

**Guru Maps:** the repo has a ready source file, [`guru-maps/fpv-tracker.ms`](guru-maps/fpv-tracker.ms). It adds an overlay named *FPV tracker* that loads `http://192.168.4.1/` and refreshes it every 0.017 minute (about 1 s; `updateInterval` is in minutes).

1. Copy the file to the phone (AirDrop, Files, or download it from GitHub in the phone's browser).
2. Open it with Guru Maps; it is added as a map source.
3. Enable the *FPV tracker* overlay in the map sources, join the `fpv-tracker` network, and open the map where the drone is.

Source files and `updateInterval` are described in the [Guru Maps manual](https://gurumaps.app/docs/manual/map-sources).

**How often the marker moves** is set by the radio, not by Guru Maps: the map asks every second, but a new GPS point arrives only as often as the ELRS telemetry carries one. The rule of thumb is the number of telemetry slots per second, `Packet Rate / Telemetry Ratio` (ELRS Lua script on the radio). Measured with the board:

| Packet Rate | Telemetry Ratio | Slots/s | Backpack frames/s | GPS point every |
|---|---|---|---|---|
| 50 Hz | 1:8 | ~6 | ~5.5 | ~2.3–2.8 s |
| 50 Hz | 1:2 | 25 | ~11.5 | ~0.5 s |

More telemetry means fewer control packets (at 1:2 every second packet is telemetry), so 1:2 is fine for finding a drone on the ground but not something to fly with. Other combinations with the same slots/s (for example 25 Hz with 1:4) should give about the same rate.

**Tested (10 Dec 2026):** with Guru Maps open on the map, the *FPV tracker* marker appears and follows the drone when it is carried around; Guru Maps also shows the bearing and distance to it. Guru Maps polls only while it is on screen; after coming back to the app the marker updates by itself. Nothing is lost meanwhile: the board keeps the last good position, so the first refresh shows it with its age.

What the same test showed in the serial log:

- The first fix came about 10 s after the drone was powered; the points before it (0 and 3 satellites) were `[ignored]`. On an earlier day the same drone had no fix for 20+ minutes (satellites locked but unused, uniformly weak signal), most likely outside interference.
- After the link was lost, the last good position stayed and its age kept growing.
- `alt` sometimes reads 0 m while the drone moves, even with 20+ satellites. The cause is not known yet; the filter does not use altitude.
- Heading jumps randomly when the drone stands still, which is why it is not in the GeoJSON.
- `WiFiClient ... Connection reset by peer` in the log means the phone dropped the connection mid-answer (app closed, phone left the network). It is harmless.

The Wi-Fi radio is shared: the same channel 1 serves the phone and listens to the backpack, and `dropped` stays 0 while the phone refreshes the page.

The access point uses a reduced transmit power (8.5 dBm): the small antenna of the SuperMini gave an unstable network at full power.

### 4. Run the tests on the computer

```bash
make -C test/host
```

"Host" is your computer; "target" is the ESP32. Code in `lib/elrs_telem` has no Arduino dependencies, so it can be built and tested here in seconds without a board.

### 5. Editor: code completion without red squiggles

The repo is set up for the **clangd** extension (VS Code may suggest it, together with PlatformIO, from `.vscode/extensions.json`).

1. Build once (`pio run`), so the ESP32 toolchain is downloaded.
2. Generate the compilation database: PlatformIO sidebar → Project Tasks → *esp32c3_supermini* → Advanced → **Compilation Database**. It writes `compile_commands.json` (not committed: it holds paths of your machine).
3. Turn off Microsoft's C/C++ IntelliSense so the two don't fight: Settings → `C_Cpp.intelliSenseEngine` → `disabled`.
4. Cmd+Shift+P → **clangd: Restart language server**.

What makes it work:
- `.vscode/settings.json` lets clangd ask the ESP32 compiler (`riscv32-esp-elf-g++`) where its system headers are (`--query-driver`). Without it clangd treats the code as macOS code and reports errors inside `Arduino.h`.
- `.clangd` drops GCC-only flags that clang does not understand. Do **not** add `--target` there: clangd then passes it to GCC, which fails.
- `.clang-format` (Google style) is used for format-on-save, so the editor formats code the same way as the rest of the repo.

Check: hover over `Serial` — you should see its type; Cmd+click opens its definition.

Re-run step 2 of this section after adding new source files or libraries.

## Layout

```
platformio.ini          build settings for the ESP32-C3 SuperMini
guru-maps/              Guru Maps source file (.ms) for the phone
src/main.cpp            firmware: setup, loop, printing
src/espnow_rx.*         Wi-Fi sniffing, filter, UID lock, ring buffer (board-specific)
src/ap_server.*         Wi-Fi access point and the tiny HTTP server (board-specific)
lib/elrs_telem/         portable logic, no Arduino: MSP v2, CRSF, ESP-NOW frame parser,
                        track (last good fix), trail (flown path), geojson (builds the answer)
test/host/              tests for lib/elrs_telem, run on the computer
```

## Workflow

Git-flow: `main` holds released versions, `develop` the integration branch. Every change goes through a `feature/*` branch and a pull request into `develop`.
