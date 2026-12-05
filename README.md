# elrs-telem-backpack

ESP32-C3 receiver for ExpressLRS TX-backpack telemetry over ESP-NOW: live GPS overlay for Guru Maps and CSV logging.

Built step by step, one small pull request per idea. Current step: **development environment** — the board blinks and says hello, and the first test runs on the computer.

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
alive, uptime 2 s
```

**If upload fails** ("No serial data received", port not found): hold **BOOT**, tap **RESET**, release **BOOT**, then upload again. After flashing, tap RESET once. Use a USB cable that carries data, not only power.

### 3. Run the tests on the computer

```bash
make -C test/host
```

"Host" is your computer; "target" is the ESP32. Code in `lib/elrs_telem` has no Arduino dependencies, so it can be built and tested here in seconds without a board.

## Layout

```
platformio.ini          build settings for the ESP32-C3 SuperMini
src/main.cpp            firmware (board-specific: Arduino, Wi-Fi, ...)
lib/elrs_telem/         portable logic, no Arduino (protocols, maths)
test/host/              tests for lib/elrs_telem, run on the computer
```

## Workflow

Git-flow: `main` holds released versions, `develop` the integration branch. Every change goes through a `feature/*` branch and a pull request into `develop`.
