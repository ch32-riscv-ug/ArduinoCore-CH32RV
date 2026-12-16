// Keep a few settings in the internal flash across resets: two units written in turn, so a power cut while saving
// leaves the previous settings.
//
// Advanced use. An SD card or an I2C EEPROM is the recommended place for data that must last. Here:
// - each save erases a unit; the flash wears out (10K erases on some series), so save on a user action, not on
//   a timer (two units halve the wear of each);
// - re-uploading the sketch may erase the units (depends on the route and the tool version);
// - on V003, V00x, M030, V103, L103, X035 and V205 the CPU stops for a few ms while saving (UART bytes are lost,
//   millis() still counts the time).
//
// Send a number to set the interval and save it; reset the board to see it come back.
#include <ch32rv_flash.h>

struct Settings {
  uint16_t interval_ms;
  uint8_t mode;
  uint8_t level;
};
const Settings kDefaults = {500, 1, 3};

// Change kVersion whenever Settings changes. What another layout, or another sketch, left there then reads as
// "nothing saved" instead of as wrong values.
const uint16_t kVersion = 1;

struct Saved {
  uint16_t version, size;
  Settings settings;
};
// Two copies (a unit each, 64 B to 8 KiB by series), written in turn: a save cut off leaves the one before.
CH32RV_FLASH_STORE_DUAL(Saved, store);

bool loadSettings(Settings &s) {
  Saved d;
  if (!CH32RV_FLASH_READ(store, &d)) return false;                        // never saved, or both copies damaged
  if (d.version != kVersion || d.size != sizeof(Settings)) return false;  // another layout
  s = d.settings;
  return true;
}

bool saveSettings(const Settings &s) {
  const Saved d = {kVersion, sizeof(Settings), s};
  Saved old;
  if (CH32RV_FLASH_READ(store, &old) && memcmp(&old, &d, sizeof d) == 0) return true;  // unchanged: spare the flash
  return CH32RV_FLASH_WRITE(store, &d);  // over the older copy; the newer one stays until this one is whole
}

Settings settings;

void setup() {
  Serial.begin(115200);
  delay(300);
  const bool loaded = loadSettings(settings);
  if (!loaded) settings = kDefaults;
  Serial.print(loaded ? "loaded" : "defaults");
  Serial.print(" interval ");
  Serial.println(settings.interval_ms);
}

void loop() {
  if (Serial.available()) {
    const long v = Serial.parseInt();
    if (v > 0 && v < 65536) {
      settings.interval_ms = v;
      Serial.print(saveSettings(settings) ? "saved interval " : "save failed, interval ");
      Serial.println(settings.interval_ms);
    }
  }
}
