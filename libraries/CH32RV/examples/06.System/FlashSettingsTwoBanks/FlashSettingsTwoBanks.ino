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

struct Bank {
  uint16_t crc;  // CRC-16 of the rest of the bank
  uint16_t gen;  // one more than the other bank's at each save
  uint16_t version, size;
  Settings settings;
};
// Two stores, a unit each (64 B to 8 KiB by series): writing one leaves the other as it was.
CH32RV_FLASH_STORE(Bank, bank0);
CH32RV_FLASH_STORE(Bank, bank1);

uint16_t crc16(const Bank &b) {
  const uint8_t *p = (const uint8_t *)&b;
  uint16_t c = 0xFFFF;
  for (uint32_t i = sizeof b.crc; i < sizeof b; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xA001 & -(c & 1));
  }
  return c;
}

// Both banks into RAM; returns the one saved last, -1 when neither is whole (never saved, or both damaged).
int newest(Bank *b) {
  CH32RV_FLASH_READ(bank0, &b[0]);
  CH32RV_FLASH_READ(bank1, &b[1]);
  const bool ok0 = crc16(b[0]) == b[0].crc, ok1 = crc16(b[1]) == b[1].crc;
  if (ok0 && ok1) return (int16_t)(b[1].gen - b[0].gen) > 0;
  return ok0 ? 0 : ok1 ? 1 : -1;
}

bool loadSettings(Settings &s) {
  Bank b[2];
  const int k = newest(b);
  if (k < 0 || b[k].version != kVersion || b[k].size != sizeof(Settings)) return false;
  s = b[k].settings;
  return true;
}

bool saveSettings(const Settings &s) {
  Bank b[2];
  const int k = newest(b);
  Bank n = {0, uint16_t(k < 0 ? 0 : b[k].gen), kVersion, sizeof(Settings), s};
  if (k >= 0 && memcmp(&n.version, &b[k].version, sizeof n - offsetof(Bank, version)) == 0) {
    return true;  // unchanged: spare the flash
  }
  n.gen++;
  n.crc = crc16(n);
  // Over the older bank; the newer one stays until this one is whole.
  return k == 0 ? CH32RV_FLASH_WRITE(bank1, &n) : CH32RV_FLASH_WRITE(bank0, &n);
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
