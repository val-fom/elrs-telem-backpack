// Step 1: prove the toolchain works end to end.
// Build -> flash -> the LED blinks and the board says hello on USB serial.

#include <Arduino.h>
#include <stdint.h>

// The ESP32-C3 SuperMini has a blue LED on GPIO8. It is wired "active low":
// writing LOW turns it on, HIGH turns it off.
constexpr int LED_PIN = 8;
constexpr bool LED_ACTIVE_LOW = true;

static void setLed(bool on) {
  digitalWrite(LED_PIN, (on != LED_ACTIVE_LOW) ? HIGH : LOW);
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  Serial.begin(115200);
  delay(1500);  // native USB needs a moment before the monitor can see output

  Serial.println();
  Serial.println("elrs-telem-backpack: hello");
  Serial.printf("Chip: %s rev %d, %d core(s), %lu MHz\n", ESP.getChipModel(),
                ESP.getChipRevision(), ESP.getChipCores(),
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %lu KB, free heap: %lu bytes\n",
                (unsigned long)(ESP.getFlashChipSize() / 1024),
                (unsigned long)ESP.getFreeHeap());

  // Factory MAC address burned into the chip (eFuse). Later steps will
  // replace the Wi-Fi MAC with one derived from the ELRS bind phrase.
  const uint64_t mac = ESP.getEfuseMac();
  Serial.printf("Factory MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                (unsigned)(mac & 0xFF), (unsigned)((mac >> 8) & 0xFF),
                (unsigned)((mac >> 16) & 0xFF), (unsigned)((mac >> 24) & 0xFF),
                (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
}

void loop() {
  static uint32_t lastBlinkMs = 0, lastPrintMs = 0;
  static bool ledOn = false;
  const uint32_t now = millis();

  // Non-blocking blink: check the clock instead of calling delay(),
  // so the loop stays free for other work in later steps.
  if (now - lastBlinkMs >= 500) {
    lastBlinkMs = now;
    ledOn = !ledOn;
    setLed(ledOn);
  }

  if (now - lastPrintMs >= 2000) {
    lastPrintMs = now;
    Serial.printf("alive, uptime %lu s\n", (unsigned long)(now / 1000));
  }
}
