/* The ESP32-P4 (its OTG HS port) as a USB device for tests/peer/usb/host/input, the same device as
 * host_input/peer_pico: two HID interfaces and two CDC ports. The DUT (CH32RVUsbHost) is the host.
 *   HID 0  gamepad (report ID 1), system control (ID 2), a vendor collection (ID 3) with 8-byte input,
 *          output and feature reports, and an NKRO keyboard (ID 4) - one report descriptor, the Pico's
 *   HID 1  a boot-protocol keyboard on an interface of its own (EspUsbDeviceHidKeyboard)
 *   CDC 0  echoes every byte;  CDC 1  echoes every byte plus one
 * Six IN endpoints: the P4's high-speed controller has seven, the ESP32-S3 four - so this sketch is for
 * the P4 only (the runner skips the S3 for this case).
 *
 * Commands, one per line on Serial; answers start "S3D ", as host_input/peer_pico's ("PD "):
 *   ?  gamepad <x> <y> <buttons>  system <value>  vin <hex>  key <keycode>  nkro <mods> <key> ...
 *   feature <hex>  last  proto  leds  line <port>  send <port> <hex>  desclen  replug <ms> */
#include <Arduino.h>
#include <EspUsbDevice.h>

enum { RID_GAMEPAD = 1, RID_SYSTEM, RID_VENDOR, RID_NKRO };

/* host_input/peer_pico's descriptor0, byte for byte (TinyUSB's gamepad and system control macros expanded). */
static const uint8_t descriptor0[] = {
    /* gamepad, ID 1: x, y, z, rz, rx, ry (int8), hat (4 bits + pad), 32 buttons */
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x85, RID_GAMEPAD,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x09, 0x33, 0x09, 0x34,
    0x15, 0x81, 0x25, 0x7f, 0x95, 0x06, 0x75, 0x08, 0x81, 0x02,
    0x05, 0x01, 0x09, 0x39, 0x15, 0x01, 0x25, 0x08, 0x35, 0x00, 0x46, 0x3b, 0x01, 0x95, 0x01, 0x75, 0x08, 0x81, 0x02,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x20, 0x15, 0x00, 0x25, 0x01, 0x95, 0x20, 0x75, 0x01, 0x81, 0x02,
    0xc0,
    /* system control, ID 2: a 2-bit selector (1 power down, 2 sleep, 3 wake up) and 6 bits of pad */
    0x05, 0x01, 0x09, 0x80, 0xa1, 0x01, 0x85, RID_SYSTEM,
    0x15, 0x01, 0x25, 0x03, 0x95, 0x01, 0x75, 0x02, 0x09, 0x81, 0x09, 0x82, 0x09, 0x83, 0x81, 0x00,
    0x95, 0x01, 0x75, 0x06, 0x81, 0x01,
    0xc0,
    /* vendor, ID 3: 8 bytes each of input, output and feature */
    0x06, 0x00, 0xff, 0x09, 0x01, 0xa1, 0x01, 0x85, RID_VENDOR,
    0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x08,
    0x09, 0x02, 0x81, 0x02, 0x09, 0x03, 0x91, 0x02, 0x09, 0x04, 0xb1, 0x02,
    0xc0,
    /* an NKRO keyboard, ID 4: the modifier byte, then a bitmap of usages 0 .. 135 (17 bytes) */
    0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, RID_NKRO,
    0x05, 0x07, 0x19, 0xe0, 0x29, 0xe7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x19, 0x00, 0x29, 0x87, 0x95, 0x88, 0x81, 0x02,
    0xc0,
};

static uint8_t lastOutput[8], lastFeature[8];

/* The vendor collection's output (interrupt OUT or SET_REPORT) and feature (SET_REPORT) reports. */
class InputHid : public EspUsbDeviceHidCustom
{
public:
  InputHid(EspUsbDevice &device) : EspUsbDeviceHidCustom(device, descriptor0, sizeof descriptor0, 64) {}
  void onHidSetReport(uint8_t reportId, uint8_t reportType, const uint8_t *data, uint16_t length) override
  {
    /* The report as it came, its ID first: EspUsbDevice passes SET_REPORT's data whole (reportId from wValue)
     * and an interrupt OUT report with reportId 0. */
    if (!length || data[0] != RID_VENDOR || (reportId && reportId != RID_VENDOR)) return;
    data++;
    length--;
    uint8_t *to = reportType == ESP_USB_DEVICE_HID_REPORT_TYPE_FEATURE ? lastFeature : lastOutput;
    memset(to, 0, 8);
    memcpy(to, data, length > 8 ? 8 : length);
  }
};

EspUsbDevice device;
InputHid hid0(device);
EspUsbDeviceHidKeyboard keyboard(device);
EspUsbDeviceCdcSerial cdc0(device, "Echo");
EspUsbDeviceCdcSerial cdc1(device, "Echo plus one");
EspUsbDeviceConfig config;

static uint8_t feature[8] = {'F', 'E', 'A', 'T', 'U', 'R', 'E', '0'};
static char line[200];
static size_t used;

static int hexval(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static size_t parseHex(const char *s, uint8_t *out, size_t cap)
{
  size_t n = 0;
  while (s && s[0] && s[1] && n < cap && hexval(s[0]) >= 0 && hexval(s[1]) >= 0)
  {
    out[n++] = (uint8_t)(hexval(s[0]) << 4 | hexval(s[1]));
    s += 2;
  }
  return n;
}

static void printHex(const uint8_t *d, size_t n)
{
  for (size_t i = 0; i < n; i++) Serial.printf("%02x", d[i]);
}

/* A report of HID 0, waiting up to 2 s for the host to take the one before (as peer_pico). */
static bool report(uint8_t id, const void *data, size_t length)
{
  return hid0.sendReport(data, length, id, 2000);
}

static bool gamepad(int x, int y, uint32_t buttons)
{
  uint8_t r[11] = {(uint8_t)(int8_t)x, (uint8_t)(int8_t)y, 0, 0, 0, 0, 0,
                   (uint8_t)buttons, (uint8_t)(buttons >> 8), (uint8_t)(buttons >> 16), (uint8_t)(buttons >> 24)};
  const uint8_t zero[11] = {};
  return report(RID_GAMEPAD, r, sizeof r) && report(RID_GAMEPAD, zero, sizeof zero);
}

static bool key(uint8_t keycode)
{
  EspUsbDeviceBootKeyboardReport r = {};
  r.keys[0] = keycode;
  const EspUsbDeviceBootKeyboardReport none = {};
  return keyboard.sendReport(r, 2000) && keyboard.sendReport(none, 2000);
}

static bool nkro(uint8_t mods, const uint8_t *keys, size_t n)
{
  uint8_t r[18] = {mods};
  for (size_t i = 0; i < n; i++)
    if (keys[i] < 136) r[1 + keys[i] / 8] |= (uint8_t)(1u << (keys[i] % 8));
  const uint8_t none[18] = {};
  return report(RID_NKRO, r, sizeof r) && report(RID_NKRO, none, sizeof none);
}

static EspUsbDeviceCdcSerial &cdc(unsigned port) { return port ? cdc1 : cdc0; }

static void run(char *cmd)
{
  char *arg = strchr(cmd, ' ');
  if (arg) *arg++ = '\0';
  else arg = cmd + strlen(cmd);
  if (!strcmp(cmd, "?")) Serial.printf("S3D READY %u\n", device.ready() ? 1 : 0);
  else if (!strcmp(cmd, "gamepad"))
  {
    int x = 0, y = 0;
    unsigned long b = 0;
    sscanf(arg, "%d %d %lu", &x, &y, &b);
    Serial.printf("S3D GAMEPAD %u\n", gamepad(x, y, (uint32_t)b) ? 1 : 0);
  }
  else if (!strcmp(cmd, "system"))
  {
    const uint8_t v = (uint8_t)strtoul(arg, nullptr, 0), zero = 0;
    Serial.printf("S3D SYSTEM %u\n", report(RID_SYSTEM, &v, 1) && report(RID_SYSTEM, &zero, 1) ? 1 : 0);
  }
  else if (!strcmp(cmd, "vin"))
  {
    uint8_t d[8] = {};
    parseHex(arg, d, sizeof d);
    Serial.printf("S3D VIN %u\n", report(RID_VENDOR, d, sizeof d) ? 1 : 0);
  }
  else if (!strcmp(cmd, "key")) Serial.printf("S3D KEY %u\n", key((uint8_t)strtoul(arg, nullptr, 0)) ? 1 : 0);
  else if (!strcmp(cmd, "nkro"))
  {
    char *p = arg;
    const uint8_t mods = (uint8_t)strtoul(p, &p, 0);
    uint8_t keys[16];
    size_t n = 0;
    while (*p && n < sizeof keys)
    {
      char *q;
      const unsigned long k = strtoul(p, &q, 0);
      if (q == p) break;
      keys[n++] = (uint8_t)k;
      p = q;
    }
    Serial.printf("S3D NKRO %u\n", nkro(mods, keys, n) ? 1 : 0);
  }
  else if (!strcmp(cmd, "feature"))
  {
    memset(feature, 0, sizeof feature);
    parseHex(arg, feature, sizeof feature);
    hid0.setFeatureReport(feature, sizeof feature, RID_VENDOR);
    Serial.printf("S3D FEATURE\n");
  }
  else if (!strcmp(cmd, "last"))
  {
    Serial.printf("S3D LAST ");
    printHex(lastOutput, 8);
    Serial.printf(" ");
    printHex(lastFeature, 8);
    Serial.printf("\n");
  }
  else if (!strcmp(cmd, "proto")) Serial.printf("S3D PROTO %u\n", keyboard.protocol());
  else if (!strcmp(cmd, "leds"))
  {
    const EspUsbDeviceHidKeyboardOutputReport s = keyboard.ledState();
    Serial.printf("S3D LEDS %u\n", s.leds);
  }
  else if (!strcmp(cmd, "line"))
  {
    const unsigned port = strtoul(arg, nullptr, 10);
    const EspUsbDeviceCdcLineCoding c = cdc(port).lineCoding();
    const EspUsbDeviceCdcLineState s = cdc(port).lineState();
    Serial.printf("S3D LINE %u %lu %u %u %u %u %u\n", port, (unsigned long)c.baud, c.dataBits, c.parity, c.stopBits,
                  s.dtr ? 1 : 0, s.rts ? 1 : 0);
  }
  else if (!strcmp(cmd, "send"))
  {
    char *rest = nullptr;
    const unsigned port = strtoul(arg, &rest, 10);
    uint8_t d[64];
    const size_t n = parseHex(rest && *rest ? rest + 1 : rest, d, sizeof d);
    const bool ok = cdc(port).write(d, n) == n;
    cdc(port).flush();
    Serial.printf("S3D SENT %u\n", ok ? 1 : 0);
  }
  else if (!strcmp(cmd, "desclen"))
    Serial.printf("S3D DESCLEN %u %u\n", (unsigned)sizeof descriptor0, (unsigned)keyboard.hidReportDescriptorLength());
  else if (!strcmp(cmd, "replug"))
  {
    const uint32_t ms = strtoul(arg, nullptr, 10);
    device.end();
    delay(ms ? ms : 300);
    if (!device.begin(config)) Serial.printf("S3D BEGIN_FAILED %s\n", device.lastErrorName());
    Serial.printf("S3D REPLUG\n");
  }
  else Serial.printf("S3D UNKNOWN %s\n", cmd);
}

void setup()
{
  Serial.begin(115200);
  keyboard.enableOwnInterface();   /* a boot keyboard (subclass 1, protocol 1) on interface 1 */
  config.product = "S3 peer input";
  config.manufacturer = "EspUsbDevice";
  config.serialNumber = "S3PEERINPUT";
#if CONFIG_IDF_TARGET_ESP32P4
  config.controller = EspUsbController::HighSpeed;   /* the OTG HS port, wired to the DUT's USBHS */
#endif
  if (!device.begin(config))
    Serial.printf("S3D BEGIN_FAILED %s (HID %s)\n", device.lastErrorName(), esp_err_to_name(hid0.startError()));
  hid0.setFeatureReport(feature, sizeof feature, RID_VENDOR);
  Serial.println("S3D BOOTED");
}

void loop()
{
  for (unsigned port = 0; port < 2; port++)
  {
    uint8_t buf[64];
    size_t n = 0;
    while (n < sizeof buf && cdc(port).available() > 0)
    {
      const int c = cdc(port).read();
      if (c < 0) break;
      buf[n++] = (uint8_t)(c + (port ? 1 : 0));
    }
    if (n)
    {
      cdc(port).write(buf, n);
      cdc(port).flush();
    }
  }
  while (Serial.available())
  {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n')
    {
      line[used] = '\0';
      if (used) run(line);
      used = 0;
    }
    else if (used + 1 < sizeof line)
      line[used++] = c;
  }
  delay(1);
}
