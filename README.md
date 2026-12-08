# elrs-telem-backpack

ESP32-C3 receiver for ExpressLRS TX-backpack telemetry over ESP-NOW: live GPS overlay for Guru Maps and CSV logging.

Built step by step, one small pull request per idea. Current step: **live GPS from the air** — the board listens to the backpack of a RadioMaster radio and prints the drone's GPS position in the serial monitor.

## How it works

```
GX12 radio ── ELRS TX module ── backpack ── ESP-NOW (Wi-Fi, channel 1) ──▶ this board
                                                                         │
   MSP v2 frame  ──▶  CRSF telemetry frame  ──▶  GPS: lat, lon, speed, heading, altitude, satellites
```

The board puts its Wi-Fi radio into *promiscuous* mode and hears every frame on channel 1. It keeps only ESP-NOW frames that carry a valid MSP frame, and locks onto the first destination address it sees (the backpack's bind UID). So it needs neither the bind phrase nor your Wi-Fi password.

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

Expected result: the blue LED blinks twice a second, and the monitor shows

```
elrs-telem-backpack: hello
Chip: ESP32-C3 rev ...
Factory MAC: ...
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
- **Trust a position only with enough satellites.** With 0 satellites the GPS module sends garbage, and it is printed too (filtering is the next step). After a cold start wait for 6 or more.
- If `frames` stays 0 with the radio on: check *Telemetry = ESPNOW*, and that the radio and the backpack are powered.

**Known limit:** the board locks onto the *first* backpack it hears. If another pilot's radio is on nearby at that moment, reset the board with only your radio on.

**If upload fails** ("No serial data received", port not found): hold **BOOT**, tap **RESET**, release **BOOT**, then upload again. After flashing, tap RESET once. Use a USB cable that carries data, not only power.

### 3. Run the tests on the computer

```bash
make -C test/host
```

"Host" is your computer; "target" is the ESP32. Code in `lib/elrs_telem` has no Arduino dependencies, so it can be built and tested here in seconds without a board.

### 4. Editor: code completion without red squiggles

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

Re-run step 2 after adding new source files or libraries.

## Layout

```
platformio.ini          build settings for the ESP32-C3 SuperMini
src/main.cpp            firmware: setup, loop, printing
src/espnow_rx.*         Wi-Fi sniffing, filter, UID lock, ring buffer (board-specific)
lib/elrs_telem/         portable logic, no Arduino: MSP v2, CRSF, ESP-NOW frame parser
test/host/              tests for lib/elrs_telem, run on the computer
```

## Workflow

Git-flow: `main` holds released versions, `develop` the integration branch. Every change goes through a `feature/*` branch and a pull request into `develop`.
