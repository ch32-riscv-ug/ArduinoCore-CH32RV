/* The RP2040 as USB host for tests/peer/usb/device: the DUT (a CH32 running
 * CH32RVUsbDevice) is the device. TinyUSB's host stack on the RP2040's own
 * controller (Adafruit TinyUSB Library, patched by the runner) is independent
 * of the DUT's stack, so a pass here is interoperability.
 *
 * The same commands as peer_s3 (EspUsbHost), on the RTT console (SEGGER RTT
 * over the probe's SWD); every answer and event is a line starting "P ". The
 * TinyUSB callbacks only record or print: the commands run from loop(), and
 * every wait keeps the host stack running (pump()).
 *
 *   ping                 P PONG
 *   dev                  P DEV ... / P ITF ... per interface / P DEVEND <n>
 *   cdc <hex>            P CDC <hex echoed back within 2 s>
 *   cdcbig <n>           P CDCBIG <n> <ok> <bytes back>  (patterned echo)
 *   baud <n>             P BAUD <ok>
 *   hidv <hex>           P HIDV_SENT <ok>     (vendor output report; the first byte is its ID)
 *   leds <bits>          P LEDS <ok>
 *   midi <ch> <n> <v>    P MIDI_SENT <ok>
 *   net                  P NETOPEN <ok>
 *   netsend              P NETSENT <ok>       (broadcast, EtherType 0x88B5)
 *   netstat              P NETRX <frames> <frames of 0x88B5>
 *   ipping <a.b.c.d>     from 192.168.7.2 (MAC 02:00:00:00:50:49): an ARP request for the address, then
 *                        an ICMP echo request to the MAC that answered: P IPPING <ARP answered> <echo answered>
 *                        <the MAC, 12 hex digits>
 *   ipudp <a.b.c.d> <port> <hex>
 *                        a UDP datagram from port 40000 (after ipping): P IPUDP <answered> <payload, hex>
 *   vend <hex>           P VEND <hex echoed back within 2 s>
 *   vhalt <hex>          P VHALT <IN halted> <IN refused> <hex> <OUT halted> <OUT refused>   (SET_FEATURE(ENDPOINT_HALT)
 *                        on the vendor IN, the bytes written meanwhile, CLEAR_FEATURE, then what comes back within
 *                        2 s; then the same halt on OUT, whose write is refused, cleared as well)
 *   vlost <request> <n> <packets>
 *                        P VLOST <n1> <n2> <same> <status> <ms>   (a vendor request IN of n bytes; packets of the
 *                        answer are taken as usual, the next one - its last - gets no ACK, as when the host's ACK is
 *                        lost on the wire: the bytes of the answer, the bytes when that packet is asked for again -
 *                        again no ACK - and whether they are the same, whether the device then took the status
 *                        stage, and after how long)
 *   vtwice <hex>         P VTWICE <packets> <refused> <status> <hex read back>   (vendor request 0x11 with the bytes,
 *                        every data packet sent twice, as when the device's ACK is lost on the wire, the status
 *                        stage taken without an ACK; then 0x12 reads them: the packets of the data, how many of the
 *                        second ones the device did not take, whether the empty status packet came)
 *   vbtwice <hex>        P VBTWICE <packets> <refused> <hex>   (the bytes to the vendor bulk OUT, every packet sent
 *                        twice as well; then what comes back within 2 s)
 *   vreq                 P VREQ <ok> <answer as text>
 *   vreqout <hex>        P VREQOUT <ok> <hex read back>   (vendor request 0x11 with the bytes, 0x12 reads them)
 *   msc                  P MSC <ok> <vendor> <product> <blocks> <block size>
 *   mscraw <lba>         P MSCRAW <ok>        (write a pattern, read it back, restore)
 *   mscwrite <text>      P MSCWRITE <ok>      (/HOST.TXT on the FAT volume)
 *   mscread              P MSCREAD <ok> <first line of /README.TXT>
 *   mscblk <lba> <n>     P MSCBLK <ok> <sense key> <asc> <ascq>  (one READ(10) of n blocks, n <= 4)
 *   msctur               P MSCTUR <ok> <sense key> <asc> <ascq>  (TEST UNIT READY; the sense when it fails)
 *   ccid                 P CCID <ok> <ATR hex>
 *   apdu <hex>           P APDU <ok> <response hex> <SW hex>
 *   dfu                  P DFU <found> <ok>   (DFU_DETACH to the runtime interface; ok 0 when stalled)
 *   hididle <d> <ms>     P HIDIDLE <ok> <vendor input reports in <ms>>  (SET_IDLE duration d x 4 ms,
 *                        report ID 0, to the HID interface)
 *   reset                P RESET              (the network counters start over)
 *   cdcports             P CDCPORTS <CDC interfaces mounted>
 *   cdcn <idx> <hex>     P CDCN <idx> <hex back within 2 s>   (any CDC interface by TinyUSB's index)
 *   cdcline <idx> <baud> <bits> <parity> <stop>   P CDCLINE <ok>   (SET_LINE_CODING)
 *   cdcctl <idx> <dtr> <rts>                      P CDCCTL <ok>    (SET_CONTROL_LINE_STATE)
 *
 * Events: P CONNECTED <addr> <vid> <pid> <product> / P DISCONNECTED <addr>
 * <vid> <pid> / P KEY <p|r> <keycode> <ascii> / P HIDVIN <hex> /
 * P MIDI <cin> <status> <d1> <d2> / P NOTE <text> (MSC mount, for the logs) /
 * P HIDIN <instance> <report hex, ID first> (any other HID report: mouse, gamepad, consumer, system,
 * an NKRO keyboard, a custom report).
 *
 * Not here: the speaker, microphone and camera (peer_s3's audioin / audioout /
 * video). The RP2040's host controller driver has no isochronous transfers. */
#include <Adafruit_TinyUSB.h>
#include <RTTStream.h>
#include <hardware/irq.h>
#include <hardware/structs/usb.h>
#include <hardware/structs/usb_dpram.h>
#include <SEGGER_RTT.h>   /* _SEGGER_RTT: a larger console input buffer (rttDown) */
#include "peer_fat.h"
#include "peer_pico.h"

RTTStream rtt;

/* The console's input from the host: 2 KB in place of RTT Stream's 16 bytes, which took the firmware case's 512-byte
 * fwput lines at 300 bytes a second. Written into the control block: SEGGER_RTT_ConfigDownBuffer() leaves buffer 0's
 * address and size alone. Right behind rtt's constructor, which makes the block: a console reads it once, when it opens. */
static char rttDown[2048];
static struct RttDown
{
  RttDown()
  {
    _SEGGER_RTT.aDown[0].pBuffer = rttDown;
    _SEGGER_RTT.aDown[0].SizeOfBuffer = sizeof rttDown;
  }
} rttDownReady;

/* printf to the console. RTTStream's own printf writes hex digits in upper case; the lines are lower case. */
static void say(const char *format, ...)
{
  char text[256];
  va_list ap;
  va_start(ap, format);
  vsnprintf(text, sizeof text, format, ap);
  va_end(ap);
  rtt.print(text);
}
Adafruit_USBH_Host USBHost;
Adafruit_USBH_CDC cdc;

static void pump() { USBHost.task(); }

static void pause(uint32_t ms)
{
  const uint32_t t0 = millis();
  while (millis() - t0 < ms) pump();
}

/* ------------------------------------------------------------ hex */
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
  while (s[0] && s[1] && n < cap)
  {
    const int h = hexval(s[0]), l = hexval(s[1]);
    if (h < 0 || l < 0) break;
    out[n++] = (uint8_t)(h << 4 | l);
    s += 2;
  }
  return n;
}

static void printHex(const uint8_t *d, size_t n)
{
  for (size_t i = 0; i < n; i++) say("%02x", d[i]);
}

/* ------------------------------------------------------------ the device */
static Device dev;
static volatile uint8_t mounted;    /* set by tuh_mount_cb, announced from loop() */
static uint8_t config[1024];
static uint16_t configLength;
static void gone(uint8_t daddr);

static void utf16(const uint16_t *s, char *out, size_t cap)
{
  size_t n = 0;
  const size_t chars = ((s[0] & 0xFF) - 2) / 2;
  for (size_t i = 0; i < chars && n + 1 < cap; i++) out[n++] = (char)(s[1 + i] < 128 ? s[1 + i] : '?');
  out[n] = '\0';
}

/* The interface (alternate 0) of class / subclass, or -1. */
static int findInterface(uint8_t cls, int sub)
{
  int found = -1;
  walkConfig(config, configLength, [&](const uint8_t *d)
       {
         if (d[1] == TUSB_DESC_INTERFACE && d[3] == 0 && d[5] == cls && (sub < 0 || d[6] == sub)) { found = d[2]; return false; }
         return true; });
  return found;
}

/* The bulk (or interrupt) endpoints of interface `itf` at `alt`: their descriptors. */
static void endpointsOf(int itf, uint8_t alt, const tusb_desc_endpoint_t **in, const tusb_desc_endpoint_t **out)
{
  bool inside = false;
  *in = *out = nullptr;
  walkConfig(config, configLength, [&](const uint8_t *d)
       {
         if (d[1] == TUSB_DESC_INTERFACE) inside = d[2] == itf && d[3] == alt;
         else if (inside && d[1] == TUSB_DESC_ENDPOINT && (d[3] & 3) == TUSB_XFER_BULK)
         {
           if (d[2] & 0x80) { if (!*in) *in = (const tusb_desc_endpoint_t *)d; }
           else if (!*out) *out = (const tusb_desc_endpoint_t *)d;
         }
         return true; });
}

static bool claimedClass(uint8_t cls, uint8_t sub)
{
  return cls == 0x02 ? sub == 0x02 : cls == 0x0A || cls == 0x03 || cls == 0x08 || (cls == 0x01 && sub == 0x03);
}

static void cmdDev()
{
  unsigned n = 0;
  if (dev.address && dev.announced)
  {
    n = 1;
    say("P DEV %u %04x %04x %u %04x %02x %s|%s|%s\n", dev.address, dev.vid, dev.pid,
               tuh_speed_get(dev.address) == TUSB_SPEED_LOW ? 0 : 1, dev.usb, dev.deviceClass, dev.manufacturer,
               dev.product, dev.serial);
    walkConfig(config, configLength, [&](const uint8_t *d)
         {
           if (d[1] == TUSB_DESC_INTERFACE)
             say("P ITF %u %u %u %02x %02x %02x %u\n", dev.address, d[2], d[3], d[5], d[6], d[7],
                        claimedClass(d[5], d[6]) ? 1 : 0);
           return true; });
  }
  say("P DEVEND %u\n", n);
}

/* ------------------------------------------------------------ transfers */

static void waitDone(tuh_xfer_t *x)
{
  Wait *w = (Wait *)x->user_data;
  w->result = x->result;
  w->actual = x->actual_len;
  w->done = true;
}

/* Until done, the device gone or `ms` up; false when not done. */
static bool waitFor(Wait &w, uint32_t ms)
{
  const uint32_t t0 = millis();
  while (!w.done && dev.address && millis() - t0 < ms) pump();
  return w.done;
}

/* A control transfer; the result (XFER_RESULT_INVALID when it never finished). */
static xfer_result_t control(uint8_t type, uint8_t request, uint16_t value, uint16_t index, void *data, uint16_t length,
                             uint32_t *actual = nullptr, uint32_t ms = 2000)
{
  static tusb_control_request_t setup;
  setup.bmRequestType = type;
  setup.bRequest = request;
  setup.wValue = value;
  setup.wIndex = index;
  setup.wLength = length;
  static Wait w;
  w = Wait{false, XFER_RESULT_INVALID, 0};
  tuh_xfer_t x = {};
  x.daddr = dev.address;
  x.ep_addr = 0;
  x.setup = &setup;
  x.buffer = (uint8_t *)data;
  x.complete_cb = waitDone;
  x.user_data = (uintptr_t)&w;
  if (!dev.address || !tuh_control_xfer(&x)) return XFER_RESULT_FAILED;
  waitFor(w, ms);
  if (actual) *actual = w.actual;
  return w.done ? w.result : XFER_RESULT_INVALID;
}

/* GET_DESCRIPTOR through control(): every request of this sketch has a time limit (TinyUSB's _sync calls wait
 * without one, and a device that leaves in the middle left the RP2040 waiting). */
static bool descriptor(uint8_t type, uint8_t index, uint16_t language, void *buffer, uint16_t length)
{
  return control(0x80, 6, (uint16_t)(type << 8 | index), language, buffer, length) == XFER_RESULT_SUCCESS;
}

static void fetchString(uint8_t index, char *out, size_t cap)
{
  static uint16_t buf[64];
  out[0] = '\0';
  if (index && descriptor(TUSB_DESC_STRING, index, 0x0409, buf, sizeof buf)) utf16(buf, out, cap);
}

static void announce()
{
  static tusb_desc_device_t d;
  dev.address = mounted;
  if (!descriptor(TUSB_DESC_DEVICE, 0, 0, &d, sizeof d)) return;
  dev.vid = d.idVendor;
  dev.pid = d.idProduct;
  dev.usb = d.bcdUSB;
  dev.deviceClass = d.bDeviceClass;
  fetchString(d.iManufacturer, dev.manufacturer, sizeof dev.manufacturer);
  fetchString(d.iProduct, dev.product, sizeof dev.product);
  fetchString(d.iSerialNumber, dev.serial, sizeof dev.serial);
  configLength = 0;
  if (descriptor(TUSB_DESC_CONFIGURATION, 0, 0, config, 9))
  {
    uint16_t total = (uint16_t)(config[2] | config[3] << 8);
    if (total > sizeof config) total = sizeof config;
    if (descriptor(TUSB_DESC_CONFIGURATION, 0, 0, config, total)) configLength = total;
  }
  if (!dev.address) return;
  dev.announced = true;
  say("P CONNECTED %u %04x %04x %s\n", dev.address, dev.vid, dev.pid, dev.product);
}

static xfer_result_t lastResult;   /* bulk()'s last one: XFER_RESULT_TIMEOUT when it never ended */

/* One transfer on a bulk endpoint this sketch opened; bytes moved, -1 on failure or time out. */
static int bulk(uint8_t ep, uint8_t *data, uint16_t length, uint32_t ms)
{
  static Wait w;
  lastResult = XFER_RESULT_TIMEOUT;
  w = Wait{false, XFER_RESULT_INVALID, 0};
  tuh_xfer_t x = {};
  x.daddr = dev.address;
  x.ep_addr = ep;
  x.buffer = data;
  x.buflen = length;
  x.complete_cb = waitDone;
  x.user_data = (uintptr_t)&w;
  if (!dev.address || !tuh_edpt_xfer(&x)) return -1;
  if (!waitFor(w, ms))
  {
    if (dev.address) tuh_edpt_abort_xfer(dev.address, ep);
    return -1;
  }
  lastResult = w.result;
  return w.result == XFER_RESULT_SUCCESS ? (int)w.actual : -1;
}

/* ------------------------------------------------------------ CDC */
static int cdcIndex = -1;                 /* the interface `cdc` (Adafruit_USBH_CDC) reads: the first mounted */
static bool cdcMounted[CFG_TUH_CDC];

static void cmdCdcN(const char *arg)
{
  char *end;
  const uint8_t idx = (uint8_t)strtoul(arg, &end, 10);
  uint8_t tx[160], rx[160];
  const size_t n = parseHex(*end ? end + 1 : end, tx, sizeof tx);
  size_t got = 0;
  if (idx < CFG_TUH_CDC && cdcMounted[idx])
  {
    uint8_t junk[64];
    while (tuh_cdc_read(idx, junk, sizeof junk)) {}
    tuh_cdc_write(idx, tx, n);
    tuh_cdc_write_flush(idx);
    const uint32_t t0 = millis();
    while (got < n && millis() - t0 < 2000)
    {
      pump();
      got += tuh_cdc_read(idx, rx + got, n - got);
    }
  }
  say("P CDCN %u ", idx);
  printHex(rx, got);
  say("\n");
}

static void cdcDone(tuh_xfer_t *x) { waitDone(x); }

static void cmdCdcLine(const char *arg)
{
  char *end;
  const uint8_t idx = (uint8_t)strtoul(arg, &end, 10);
  cdc_line_coding_t c = {};
  c.bit_rate = strtoul(end, &end, 10);
  c.data_bits = (uint8_t)strtoul(end, &end, 10);
  c.parity = (uint8_t)strtoul(end, &end, 10);
  c.stop_bits = (uint8_t)strtoul(end, &end, 10);
  static Wait w;
  w = Wait{false, XFER_RESULT_INVALID, 0};
  const bool ok = idx < CFG_TUH_CDC && cdcMounted[idx] && tuh_cdc_set_line_coding(idx, &c, cdcDone, (uintptr_t)&w) &&
                  waitFor(w, 2000) && w.result == XFER_RESULT_SUCCESS;
  say("P CDCLINE %u\n", ok ? 1 : 0);
}

static void cmdCdcCtl(const char *arg)
{
  char *end;
  const uint8_t idx = (uint8_t)strtoul(arg, &end, 10);
  const bool dtr = strtoul(end, &end, 10) != 0, rts = strtoul(end, &end, 10) != 0;
  static Wait w;
  w = Wait{false, XFER_RESULT_INVALID, 0};
  const bool ok = idx < CFG_TUH_CDC && cdcMounted[idx] &&
                  tuh_cdc_set_control_line_state(idx, (uint16_t)((dtr ? 1 : 0) | (rts ? 2 : 0)), cdcDone,
                                                 (uintptr_t)&w) &&
                  waitFor(w, 2000) && w.result == XFER_RESULT_SUCCESS;
  say("P CDCCTL %u\n", ok ? 1 : 0);
}

static size_t collectCdc(uint8_t *out, size_t want, uint32_t ms)
{
  size_t got = 0;
  const uint32_t t0 = millis();
  while (got < want && millis() - t0 < ms)
  {
    pump();
    while (got < want && cdc.available()) out[got++] = (uint8_t)cdc.read();
  }
  return got;
}

static void cmdCdc(const char *arg)
{
  uint8_t tx[96], rx[96];
  const size_t n = parseHex(arg, tx, sizeof tx);
  while (cdc.available()) cdc.read();
  cdc.write(tx, n);
  cdc.flush();
  const size_t got = collectCdc(rx, n, 2000);
  rtt.print("P CDC ");
  printHex(rx, got);
  rtt.println();
}

static void cmdCdcBig(size_t n)
{
  static uint8_t tx[4096], rx[4096];
  if (n > sizeof tx) n = sizeof tx;
  for (size_t i = 0; i < n; i++) tx[i] = (uint8_t)(i * 13 + 7);
  while (cdc.available()) cdc.read();
  size_t sent = 0, got = 0;
  const uint32_t t0 = millis();
  while ((sent < n || got < n) && millis() - t0 < 10000)
  {
    /* Only what the FIFO takes now: Adafruit's write() waits for the rest, and with the echoes not read
     * meanwhile the RP2040 stops asking for them, the DUT stops taking ours, and neither moves. */
    const size_t room = min((size_t)cdc.availableForWrite(), min((size_t)64, n - sent));
    if (room)
    {
      sent += cdc.write(tx + sent, room);
      cdc.flush();
    }
    pump();
    while (got < n && cdc.available()) rx[got++] = (uint8_t)cdc.read();
  }
  say("P CDCBIG %u %u %u\n", (unsigned)n, (got == n && memcmp(tx, rx, n) == 0) ? 1 : 0, (unsigned)got);
}

static void baudDone(tuh_xfer_t *x) { waitDone(x); }

static void cmdBaud(uint32_t baud)
{
  static Wait w;
  w = Wait{false, XFER_RESULT_INVALID, 0};
  const bool ok = cdcIndex >= 0 && tuh_cdc_set_baudrate((uint8_t)cdcIndex, baud, baudDone, (uintptr_t)&w) &&
                  waitFor(w, 2000) && w.result == XFER_RESULT_SUCCESS;
  say("P BAUD %u\n", ok ? 1 : 0);
}

/* ------------------------------------------------------------ HID */
static HidInstance hids[CFG_TUH_HID];
static volatile uint32_t hidVendorInputs;
static volatile bool setReportDone;
static volatile uint16_t setReportLength;

static const tuh_hid_report_info_t *reportOf(uint8_t idx, uint8_t id)
{
  for (uint8_t i = 0; i < hids[idx].count; i++)
    if (hids[idx].info[i].report_id == id) return &hids[idx].info[i];
  return nullptr;
}

/* The HID instance and report ID of the first report with usage page `page` (and usage, unless < 0). */
static bool findReport(bool vendor, uint8_t *idx, uint8_t *id)
{
  for (uint8_t i = 0; i < CFG_TUH_HID; i++)
    for (uint8_t k = 0; hids[i].used && k < hids[i].count; k++)
    {
      const tuh_hid_report_info_t &r = hids[i].info[k];
      if (vendor ? r.usage_page >= 0xFF00 : (r.usage_page == HID_USAGE_PAGE_DESKTOP && r.usage == HID_USAGE_DESKTOP_KEYBOARD))
      {
        *idx = i;
        *id = r.report_id;
        return true;
      }
    }
  return false;
}

static void keyboard(HidInstance &h, const uint8_t *r, uint16_t len)
{
  static const uint8_t ascii[128][2] = {HID_KEYCODE_TO_ASCII};
  if (len < 8) return;
  const uint8_t *now = r + 2;
  for (int i = 0; i < 6; i++)
    if (h.keys[i] && !memchr(now, h.keys[i], 6))
      say("P KEY r %u %u\n", h.keys[i], h.keys[i] < 128 ? ascii[h.keys[i]][0] : 0);
  for (int i = 0; i < 6; i++)
    if (now[i] && !memchr(h.keys, now[i], 6)) say("P KEY p %u %u\n", now[i], now[i] < 128 ? ascii[now[i]][0] : 0);
  memcpy(h.keys, now, 6);
}

static void cmdHidv(const char *arg)
{
  static uint8_t d[64];
  const size_t n = parseHex(arg, d, sizeof d);
  uint8_t idx, id;
  bool ok = n >= 1 && findReport(true, &idx, &id);
  if (ok && !tuh_hid_send_report(dev.address, idx, d[0], d + 1, (uint16_t)(n - 1)))
  {
    setReportDone = false;  /* no interrupt OUT: SET_REPORT */
    ok = tuh_hid_set_report(dev.address, idx, d[0], HID_REPORT_TYPE_OUTPUT, d + 1, (uint16_t)(n - 1));
    const uint32_t t0 = millis();
    while (ok && !setReportDone && millis() - t0 < 2000) pump();
    ok = ok && setReportDone && setReportLength;
  }
  say("P HIDV_SENT %u\n", ok ? 1 : 0);
}

static void cmdLeds(unsigned v)
{
  static uint8_t leds;
  uint8_t idx, id;
  leds = (uint8_t)v;
  setReportDone = false;
  bool ok = findReport(false, &idx, &id) && tuh_hid_set_report(dev.address, idx, id, HID_REPORT_TYPE_OUTPUT, &leds, 1);
  const uint32_t t0 = millis();
  while (ok && !setReportDone && millis() - t0 < 2000) pump();
  say("P LEDS %u\n", ok && setReportDone && setReportLength ? 1 : 0);
}

static void cmdHidIdle(const char *arg)
{
  unsigned duration = 0, ms = 0;
  sscanf(arg, "%u %u", &duration, &ms);
  const int itf = findInterface(0x03, -1);
  if (itf < 0)
  {
    rtt.println("P HIDIDLE 0 0");
    return;
  }
  const bool ok = control(0x21, 0x0A, (uint16_t)(duration << 8), (uint16_t)itf, nullptr, 0) == XFER_RESULT_SUCCESS;
  const uint32_t before = hidVendorInputs;
  pause(ms);
  say("P HIDIDLE %u %lu\n", ok ? 1 : 0, (unsigned long)(hidVendorInputs - before));
}

/* ------------------------------------------------------------ MIDI */
static int midiIndex = -1;

/* ------------------------------------------------------------ vendor bulk */
static uint8_t vendorIn, vendorOut;

static bool openPair(int itf, uint8_t alt, uint8_t *in, uint8_t *out)
{
  const tusb_desc_endpoint_t *i, *o;
  endpointsOf(itf, alt, &i, &o);
  if (!i || !o || !tuh_edpt_open(dev.address, i) || !tuh_edpt_open(dev.address, o)) return false;
  *in = i->bEndpointAddress;
  *out = o->bEndpointAddress;
  return true;
}

static bool openVendor()
{
  if (vendorIn) return true;
  const int itf = findInterface(0xFF, -1);
  if (itf >= 0 && openPair(itf, 0, &vendorIn, &vendorOut)) return true;
  vendorIn = 0;
  return false;
}

static size_t readVendor(uint8_t *out, size_t want, uint32_t ms)
{
  size_t got = 0;
  const uint32_t t0 = millis();
  while (got < want && millis() - t0 < ms)
  {
    const int k = bulk(vendorIn, out + got, 64, ms - (millis() - t0));
    if (k < 0) break;
    got += (size_t)k;
  }
  return got;
}

static void cmdVend(const char *arg)
{
  static uint8_t tx[128], rx[128 + 64];
  const size_t n = parseHex(arg, tx, sizeof tx);
  if (!openVendor())
  {
    rtt.println("P VEND ERR no vendor interface");
    return;
  }
  if (bulk(vendorOut, tx, (uint16_t)n, 2000) != (int)n)
  {
    rtt.println("P VEND ERR write");
    return;
  }
  const size_t got = readVendor(rx, n, 2000);
  rtt.print("P VEND ");
  printHex(rx, got);
  rtt.println();
}

/* SET_FEATURE / CLEAR_FEATURE(ENDPOINT_HALT), then whether GET_STATUS says halted. TinyUSB has no call for the
 * host's side of a clear: the driver's own (made to work in this peer's patch, sketch_support/usb_peer/pico). */
extern "C" bool hcd_edpt_clear_stall(uint8_t rhport, uint8_t daddr, uint8_t ep);

static bool haltVendor(uint8_t ep, bool on)
{
  static uint8_t status[2];
  status[0] = 0;
  control(0x02, on ? 3 : 1, 0, ep, nullptr, 0);
  if (!on) hcd_edpt_clear_stall(0, dev.address, ep);
  return control(0x82, 0, 0, ep, status, 2) == XFER_RESULT_SUCCESS && (status[0] & 1);
}

static void cmdVhalt(const char *arg)
{
  static uint8_t tx[128], rx[128 + 64];
  const size_t n = parseHex(arg, tx, sizeof tx);
  if (!openVendor())
  {
    rtt.println("P VHALT ERR no vendor interface");
    return;
  }
  const uint8_t in = vendorIn, out = vendorOut;
  const bool halted = haltVendor(in, true);
  const bool sent = bulk(out, tx, (uint16_t)n, 2000) == (int)n;
  const bool refused = bulk(in, rx, 64, 500) < 0 && lastResult == XFER_RESULT_STALLED;
  const bool still = haltVendor(in, false);
  const size_t got = sent && !still ? readVendor(rx, n, 2000) : 0;
  const bool haltedOut = haltVendor(out, true);
  const bool refusedOut = bulk(out, tx, (uint16_t)n, 500) < 0 && lastResult == XFER_RESULT_STALLED;
  haltVendor(out, false);
  say("P VHALT %u %u ", halted ? 1 : 0, refused ? 1 : 0);
  printHex(rx, got);
  say(" %u %u\n", haltedOut ? 1 : 0, refusedOut ? 1 : 0);
}

static void cmdVreq()
{
  char buf[16] = {};
  const bool ok = control(0xC0, 0x10, 0, 0, buf, sizeof buf - 1) == XFER_RESULT_SUCCESS;
  say("P VREQ %u %s\n", ok ? 1 : 0, buf);
}

/* One packet on EPX, straight at the controller: the stack's interrupt is off meanwhile. False when nothing came
 * within ms. An IN of the isochronous type gets no ACK. */
static bool rawPacket(uint32_t direction, uint32_t type, uint32_t pid, uint16_t length, uint32_t ms)
{
  const uint32_t moves = USB_SIE_CTRL_SEND_SETUP_BITS | USB_SIE_CTRL_SEND_DATA_BITS | USB_SIE_CTRL_RECEIVE_DATA_BITS |
                         USB_SIE_CTRL_START_TRANS_BITS | USB_SIE_CTRL_STOP_TRANS_BITS | USB_SIE_CTRL_PREAMBLE_EN_BITS;
  const uint32_t ends = USB_SIE_STATUS_TRANS_COMPLETE_BITS | USB_SIE_STATUS_RX_TIMEOUT_BITS |
                        USB_SIE_STATUS_STALL_REC_BITS | USB_SIE_STATUS_DATA_SEQ_ERROR_BITS;
  const bool setup = direction == USB_SIE_CTRL_SEND_SETUP_BITS;
  const uint32_t base = usb_hw->sie_ctrl & ~moves;
  hw_clear_alias(usb_hw)->sie_status = ends;
  if (!setup)
  {
    usbh_dpram->epx_ctrl = EP_CTRL_ENABLE_BITS | EP_CTRL_INTERRUPT_PER_BUFFER |
                           offsetof(usb_host_dpram_t, epx_data) | (type << EP_CTRL_BUFFER_TYPE_LSB);
    const uint32_t buffer = length | pid | USB_BUF_CTRL_SEL | USB_BUF_CTRL_LAST |
                            (direction == USB_SIE_CTRL_SEND_DATA_BITS ? USB_BUF_CTRL_FULL : 0);
    usbh_dpram->epx_buf_ctrl = buffer;
    busy_wait_at_least_cycles(12);
    usbh_dpram->epx_buf_ctrl = buffer | USB_BUF_CTRL_AVAIL;
  }
  usb_hw->sie_ctrl = base | direction;
  busy_wait_at_least_cycles(12);
  usb_hw->sie_ctrl = base | direction | USB_SIE_CTRL_START_TRANS_BITS;
  const uint32_t t0 = millis();
  bool done = false;
  while (!done && millis() - t0 < ms)
    done = setup ? (usb_hw->sie_status & USB_SIE_STATUS_TRANS_COMPLETE_BITS) != 0 : (usb_hw->buf_status & 1u) != 0;
  if (!done)
  {
    usb_hw->sie_ctrl = base | USB_SIE_CTRL_STOP_TRANS_BITS;
    while (usb_hw->sie_ctrl & USB_SIE_CTRL_STOP_TRANS_BITS) {}
  }
  usb_hw->sie_ctrl = base;
  hw_clear_alias(usb_hw)->buf_status = 1u;
  hw_clear_alias(usb_hw)->sie_status = ends;
  return done;
}

/* A vendor request's SETUP, from which on the packets are rawPacket()'s until rawEnd(). */
static bool rawBegin(uint8_t type, uint8_t request, uint16_t length)
{
  pause(20);                                            /* nothing of the stack's on EPX */
  irq_set_enabled(USBCTRL_IRQ, false);
  usb_hw->dev_addr_ctrl = dev.address;
  const uint8_t setup[8] = {type, request, 0, 0, 0, 0, (uint8_t)length, (uint8_t)(length >> 8)};
  for (unsigned i = 0; i < 8; i++) usbh_dpram->setup_packet[i] = setup[i];
  return rawPacket(USB_SIE_CTRL_SEND_SETUP_BITS, 0, 0, 0, 10);
}

static void rawEnd()
{
  usbh_dpram->epx_buf_ctrl = 0;
  irq_set_enabled(USBCTRL_IRQ, true);
}

static void cmdVlost(const char *arg)
{
  char *more;
  const uint8_t request = (uint8_t)strtoul(arg, &more, 0);
  const uint16_t length = (uint16_t)strtoul(more, &more, 0);
  uint32_t packets = strtoul(more, nullptr, 0);
  static uint8_t first[64];
  uint32_t n1 = 0, n2 = 0, took = 0, total = 0, pid = USB_BUF_CTRL_DATA1_PID;
  bool same = false, status = false;
  if (rawBegin(0xC0, request, length))
  {
    while (packets-- && rawPacket(USB_SIE_CTRL_RECEIVE_DATA_BITS, TUSB_XFER_CONTROL, pid, 64, 500))
    {
      total += usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_LEN_MASK;
      pid ^= USB_BUF_CTRL_DATA1_PID;
    }
    delay(20);                                          /* an isochronous IN is not repeated after a NAK */
    if (rawPacket(USB_SIE_CTRL_RECEIVE_DATA_BITS, TUSB_XFER_ISOCHRONOUS, pid, 64, 20))
    {
      n1 = usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_LEN_MASK;
      for (uint32_t i = 0; i < n1; i++) first[i] = usbh_dpram->epx_data[i];
      if (rawPacket(USB_SIE_CTRL_RECEIVE_DATA_BITS, TUSB_XFER_ISOCHRONOUS, pid, 64, 20))
      {
        n2 = usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_LEN_MASK;
        same = n2 == n1;
        for (uint32_t i = 0; i < n2; i++) same = same && first[i] == usbh_dpram->epx_data[i];
      }
      const uint32_t t0 = millis();
      status = rawPacket(USB_SIE_CTRL_SEND_DATA_BITS, TUSB_XFER_CONTROL, USB_BUF_CTRL_DATA1_PID, 0, 1000);
      took = millis() - t0;
    }
  }
  rawEnd();
  say("P VLOST %lu %lu %u %u %lu\n", (unsigned long)(total + n1), (unsigned long)(total + n2), same, status,
      (unsigned long)took);
}

static void cmdVtwice(const char *arg)
{
  static uint8_t data[128];
  const size_t n = parseHex(arg, data, sizeof data);
  unsigned packets = 0, refused = 0;
  bool status = false;
  if (rawBegin(0x40, 0x11, (uint16_t)n))
  {
    uint32_t pid = USB_BUF_CTRL_DATA1_PID;
    for (size_t at = 0; at < n; at += 64, pid ^= USB_BUF_CTRL_DATA1_PID, packets++)
    {
      const uint16_t now = (uint16_t)(n - at < 64 ? n - at : 64);
      for (uint16_t i = 0; i < now; i++) usbh_dpram->epx_data[i] = data[at + i];
      if (!rawPacket(USB_SIE_CTRL_SEND_DATA_BITS, TUSB_XFER_CONTROL, pid, now, 500)) break;
      if (!rawPacket(USB_SIE_CTRL_SEND_DATA_BITS, TUSB_XFER_CONTROL, pid, now, 500)) refused++;
    }
    delay(20);                                          /* an isochronous IN is not repeated after a NAK */
    status = rawPacket(USB_SIE_CTRL_RECEIVE_DATA_BITS, TUSB_XFER_ISOCHRONOUS, USB_BUF_CTRL_DATA1_PID, 64, 20) &&
             !(usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_LEN_MASK);
  }
  rawEnd();
  uint32_t actual = 0;
  memset(data, 0, sizeof data);
  if (control(0xC0, 0x12, 0, 0, data, sizeof data, &actual) != XFER_RESULT_SUCCESS) actual = 0;
  say("P VTWICE %u %u %u ", packets, refused, status);
  printHex(data, actual);
  rtt.println();
}

static void cmdVbtwice(const char *arg)
{
  static uint8_t tx[128], rx[128 + 64];
  const size_t n = parseHex(arg, tx, sizeof tx);
  if (!openVendor())
  {
    rtt.println("P VBTWICE ERR no vendor interface");
    return;
  }
  haltVendor(vendorOut, false);                         /* both sides start from DATA0 */
  unsigned packets = 0, refused = 0;
  pause(20);
  irq_set_enabled(USBCTRL_IRQ, false);
  usb_hw->dev_addr_ctrl = dev.address | (uint32_t)vendorOut << USB_ADDR_ENDP_ENDPOINT_LSB;
  uint32_t pid = 0;
  for (size_t at = 0; at < n; at += 64, pid ^= USB_BUF_CTRL_DATA1_PID, packets++)
  {
    const uint16_t now = (uint16_t)(n - at < 64 ? n - at : 64);
    for (uint16_t i = 0; i < now; i++) usbh_dpram->epx_data[i] = tx[at + i];
    if (!rawPacket(USB_SIE_CTRL_SEND_DATA_BITS, TUSB_XFER_BULK, pid, now, 500)) break;
    if (!rawPacket(USB_SIE_CTRL_SEND_DATA_BITS, TUSB_XFER_BULK, pid, now, 500)) refused++;
  }
  rawEnd();
  haltVendor(vendorOut, false);
  const size_t got = readVendor(rx, n, 2000);
  say("P VBTWICE %u %u ", packets, refused);
  printHex(rx, got);
  rtt.println();
}

static void cmdVreqOut(const char *arg)
{
  static uint8_t data[128];
  const size_t n = parseHex(arg, data, sizeof data);
  const bool ok = control(0x40, 0x11, 0, 0, data, (uint16_t)n) == XFER_RESULT_SUCCESS;
  uint32_t actual = 0;
  memset(data, 0, sizeof data);
  if (control(0xC0, 0x12, 0, 0, data, sizeof data, &actual) != XFER_RESULT_SUCCESS) actual = 0;
  rtt.print(ok ? "P VREQOUT 1 " : "P VREQOUT 0 ");
  printHex(data, actual);
  rtt.println();
}

/* ------------------------------------------------------------ mass storage */
static Wait mscWait;
static uint8_t mscStatus;   /* the CSW's bCSWStatus */

/* TinyUSB's MSC host does not look at a stage's result: after a stalled data stage it reads no CSW and reports
 * the one before, and its tag is the same for every command. So the CSW's signature is wiped once read: a
 * command whose CSW never came finds it wiped, and fails. */
static bool mscDone(uint8_t, const tuh_msc_complete_data_t *data)
{
  msc_csw_t *csw = (msc_csw_t *)data->csw;
  mscStatus = csw && csw->signature == MSC_CSW_SIGNATURE ? csw->status : 0xFF;
  if (csw) csw->signature = 0;
  mscWait.done = true;
  return true;
}

static void mscStart() { mscWait = Wait{false, XFER_RESULT_INVALID, 0}; }

/* The last command: true when it ended with a good CSW. */
static bool mscFinish(bool started, uint32_t ms = 5000)
{
  if (!started) return false;
  const uint32_t t0 = millis();
  while (!mscWait.done && dev.address && millis() - t0 < ms) pump();
  return mscWait.done && mscStatus == MSC_CSW_STATUS_PASSED;
}

static bool mscIdle(uint32_t ms = 2000)
{
  const uint32_t t0 = millis();
  while (dev.address && !tuh_msc_ready(dev.address) && millis() - t0 < ms) pump();
  return dev.address && tuh_msc_ready(dev.address);
}

static bool mscTur()
{
  mscStart();
  return mscFinish(mscIdle() && tuh_msc_test_unit_ready(dev.address, 0, mscDone, 0));
}

static void mscSense(uint8_t *key, uint8_t *asc, uint8_t *ascq)
{
  static scsi_sense_fixed_resp_t sense;
  memset(&sense, 0, sizeof sense);
  mscStart();
  if (mscFinish(mscIdle() && tuh_msc_request_sense(dev.address, 0, &sense, mscDone, 0)))
  {
    *key = sense.sense_key;
    *asc = sense.add_sense_code;
    *ascq = sense.add_sense_qualifier;
  }
}

static bool mscRead(uint32_t lba, uint8_t *buffer, uint16_t count)
{
  mscStart();
  return mscFinish(mscIdle() && tuh_msc_read10(dev.address, 0, buffer, lba, count, mscDone, 0));
}

static bool mscWrite(uint32_t lba, const uint8_t *buffer, uint16_t count)
{
  mscStart();
  return mscFinish(mscIdle() && tuh_msc_write10(dev.address, 0, buffer, lba, count, mscDone, 0));
}

static void trimCopy(char *out, const uint8_t *in, size_t n)
{
  memcpy(out, in, n);
  out[n] = '\0';
  for (int i = (int)n - 1; i >= 0 && out[i] == ' '; i--) out[i] = '\0';
}

static void cmdMsc()
{
  static scsi_inquiry_resp_t inq;
  static scsi_read_capacity10_resp_t cap;
  bool ok = false;
  /* TinyUSB's MSC driver takes commands once it has mounted the device (its own TEST UNIT READY and READ
   * CAPACITY at enumeration): say so at once rather than time each command out. */
  const uint32_t t0 = millis();
  while (dev.address && !tuh_msc_mounted(dev.address) && millis() - t0 < 8000) pump();
  if (!dev.address || !tuh_msc_mounted(dev.address))
  {
    say("P NOTE the MSC driver has not mounted the device\n");
    say("P MSC 0 - - 0 0\n");
    return;
  }
  for (int i = 0; i < 10 && !(ok = mscTur()); i++) pause(200);   /* ready, through UNIT ATTENTION */
  mscStart();
  ok = ok && mscFinish(tuh_msc_inquiry(dev.address, 0, &inq, mscDone, 0));
  mscStart();
  ok = ok && mscIdle() && mscFinish(tuh_msc_read_capacity(dev.address, 0, &cap, mscDone, 0));
  char vendor[9], product[17];
  trimCopy(vendor, inq.vendor_id, 8);
  trimCopy(product, inq.product_id, 16);
  const uint32_t blocks = ok ? tu_ntohl(cap.last_lba) + 1 : 0, size = ok ? tu_ntohl(cap.block_size) : 0;
  say("P MSC %u %s %s %lu %lu\n", ok ? 1 : 0, ok ? vendor : "-", ok ? product : "-", (unsigned long)blocks,
             (unsigned long)size);
}

static void cmdMscRaw(uint32_t lba)
{
  static uint8_t keep[512], pattern[512], back[512];
  for (size_t i = 0; i < 512; i++) pattern[i] = (uint8_t)(i ^ (lba * 31));
  bool ok = mscRead(lba, keep, 1);
  ok = ok && mscWrite(lba, pattern, 1);
  ok = ok && mscRead(lba, back, 1) && memcmp(back, pattern, 512) == 0;
  ok = mscWrite(lba, keep, 1) && ok;
  say("P MSCRAW %u\n", ok ? 1 : 0);
}

static void cmdMscBlocks(const char *arg)
{
  static uint8_t blocks[4 * 512];
  char *end = nullptr;
  const uint32_t lba = strtoul(arg, &end, 10);
  uint32_t n = strtoul(end, nullptr, 10);
  n = n < 1 ? 1 : n > 4 ? 4 : n;
  uint8_t key = 0, asc = 0, ascq = 0;
  const bool ok = mscRead(lba, blocks, (uint16_t)n);
  if (!ok && mscWait.done) mscSense(&key, &asc, &ascq);
  say("P MSCBLK %u %02x %02x %02x\n", ok ? 1 : 0, key, asc, ascq);
}

static void cmdMscTur()
{
  uint8_t key = 0, asc = 0, ascq = 0;
  const bool ok = mscTur();
  if (!ok) mscSense(&key, &asc, &ascq);
  say("P MSCTUR %u %02x %02x %02x\n", ok ? 1 : 0, key, asc, ascq);
}

static bool fatRead(uint32_t lba, uint8_t *buffer, uint16_t count) { return mscRead(lba, buffer, count); }
static bool fatWrite(uint32_t lba, const uint8_t *buffer, uint16_t count) { return mscWrite(lba, buffer, count); }
static PeerFat fat(fatRead, fatWrite);

static bool mountFat()
{
  if (!mscTur() && !mscTur()) return false;  /* UNIT ATTENTION once after a change */
  return fat.mount();
}

static void cmdMscWrite(const char *text)
{
  static char body[200];
  const int n = snprintf(body, sizeof body, "%s\r\n", text);
  const bool ok = mountFat() && fat.writeFile("HOST.TXT", (const uint8_t *)body, (uint32_t)n);
  say("P MSCWRITE %u\n", ok ? 1 : 0);
}

static void cmdMscRead()
{
  char first[96] = {};
  const bool ok = mountFat() && fat.firstLine("README.TXT", first, sizeof first);
  say("P MSCREAD %u %s\n", ok ? 1 : 0, first);
}

/* ------------------------------------------------------------ smart card (CCID) */
static uint8_t ccidIn, ccidOut, ccidSeq;
static uint8_t ccidMessage[300];

/* One command and its response: the response's length, -1 on failure. */
static int ccidExchange(uint8_t type, const uint8_t *data, uint32_t n)
{
  static uint8_t tx[300];
  if (!ccidIn)
  {
    const int itf = findInterface(0x0B, -1);
    if (itf < 0 || !openPair(itf, 0, &ccidIn, &ccidOut))
    {
      ccidIn = 0;
      return -1;
    }
  }
  memset(tx, 0, 10);
  tx[0] = type;
  tx[1] = (uint8_t)n;
  tx[2] = (uint8_t)(n >> 8);
  tx[6] = ccidSeq++;
  if (n) memcpy(tx + 10, data, n);
  if (bulk(ccidOut, tx, (uint16_t)(10 + n), 2000) != (int)(10 + n)) return -1;
  for (int tries = 0; tries < 4; tries++)
  {
    const int k = bulk(ccidIn, ccidMessage, sizeof ccidMessage, 5000);
    if (k < 10) return -1;
    if ((ccidMessage[7] & 0xC0) != 0x80) return k;   /* not "time extension": the answer */
  }
  return -1;
}

static void cmdCcid()
{
  const int k = ccidExchange(0x62, nullptr, 0);   /* IccPowerOn */
  const bool ok = k >= 10 && ccidMessage[0] == 0x80 && (ccidMessage[7] & 0x40) == 0;
  say("P CCID %u ", ok ? 1 : 0);
  if (ok) printHex(ccidMessage + 10, (size_t)(k - 10));
  rtt.println();
}

static void cmdApdu(const char *arg)
{
  uint8_t apdu[64];
  const size_t n = parseHex(arg, apdu, sizeof apdu);
  const int k = ccidExchange(0x6F, apdu, n);      /* XfrBlock */
  const bool ok = k >= 12 && ccidMessage[0] == 0x80 && (ccidMessage[7] & 0x40) == 0;
  say("P APDU %u ", ok ? 1 : 0);
  if (ok) printHex(ccidMessage + 10, (size_t)(k - 12));
  say(" %02x%02x\n", ok ? ccidMessage[k - 2] : 0, ok ? ccidMessage[k - 1] : 0);
}

/* ------------------------------------------------------------ network (CDC NCM) */
static uint8_t netIn, netOut;
static volatile uint32_t netFrames, netOurs;
static uint8_t ntbIn[2048];
static uint16_t netSeq;

static void netReceived(tuh_xfer_t *x);
static void ipSeen(const uint8_t *f, uint16_t n);

static void netArm()
{
  tuh_xfer_t x = {};
  x.daddr = dev.address;
  x.ep_addr = netIn;
  x.buffer = ntbIn;
  x.buflen = sizeof ntbIn;
  x.complete_cb = netReceived;
  if (dev.address && netIn) tuh_edpt_xfer(&x);
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static void netReceived(tuh_xfer_t *x)
{
  if (x->result == XFER_RESULT_SUCCESS && x->actual_len >= 12 && !memcmp(ntbIn, "NCMH", 4))
  {
    const uint16_t length = (uint16_t)x->actual_len;
    uint16_t ndp = le16(ntbIn + 10);
    for (int guard = 0; ndp && ndp + 8 <= length && !memcmp(ntbIn + ndp, "NCM", 3) && guard < 8; guard++)
    {
      const uint16_t ndpLength = le16(ntbIn + ndp + 4);
      for (uint16_t at = ndp + 8; at + 4 <= ndp + ndpLength && at + 4 <= length; at += 4)
      {
        const uint16_t index = le16(ntbIn + at), size = le16(ntbIn + at + 2);
        if (!index || !size) break;
        netFrames++;
        if (size >= 14 && index + 14 <= length && ntbIn[index + 12] == 0x88 && ntbIn[index + 13] == 0xB5) netOurs++;
        if (index + size <= length) ipSeen(ntbIn + index, size);
      }
      ndp = le16(ntbIn + ndp + 6);
    }
  }
  if (x->result != XFER_RESULT_STALLED) netArm();
}

static void cmdNet()
{
  const int comm = findInterface(0x02, 0x0D);
  int data = -1;
  bool afterComm = false;
  walkConfig(config, configLength, [&](const uint8_t *d)
       {
         if (d[1] == TUSB_DESC_INTERFACE && d[3] == 0)
         {
           if (afterComm && d[5] == 0x0A) { data = d[2]; return false; }
           afterComm = d[2] == comm;
         }
         return true; });
  bool ok = comm >= 0 && data >= 0 && control(0x01, 0x0B, 1, (uint16_t)data, nullptr, 0) == XFER_RESULT_SUCCESS;  /* SET_INTERFACE alt 1 */
  ok = ok && openPair(data, 1, &netIn, &netOut);
  if (ok) netArm();
  say("P NETOPEN %u\n", ok ? 1 : 0);
}

static void cmdNetSend()
{
  static uint8_t ntb[12 + 16 + 4 + 60];
  memset(ntb, 0, sizeof ntb);
  const uint16_t total = sizeof ntb;
  memcpy(ntb, "NCMH", 4);
  ntb[4] = 12;
  ntb[6] = (uint8_t)netSeq;
  ntb[7] = (uint8_t)(netSeq++ >> 8);
  ntb[8] = (uint8_t)total;
  ntb[9] = (uint8_t)(total >> 8);
  ntb[10] = 12;                                   /* the NDP */
  memcpy(ntb + 12, "NCM0", 4);
  ntb[16] = 16;                                   /* its length: one datagram and the terminator */
  ntb[20] = 32;                                   /* the datagram's index and length */
  ntb[22] = 60;
  uint8_t *f = ntb + 32;
  memset(f, 0xFF, 6);
  const uint8_t src[6] = {0x02, 0x00, 0x00, 0x00, 0x50, 0x49};
  memcpy(f + 6, src, 6);
  f[12] = 0x88;
  f[13] = 0xB5;
  memcpy(f + 14, "Pico peer frame", 15);
  const bool ok = netOut && bulk(netOut, ntb, total, 2000) == total;
  say("P NETSENT %u\n", ok ? 1 : 0);
}


/* ------------------------------------------------------------ IPv4 over the NCM link (ipping, ipudp) */
static const uint8_t ipMac[6] = {0x02, 0x00, 0x00, 0x00, 0x50, 0x49};
static const uint8_t ipOwn[4] = {192, 168, 7, 2};
static uint8_t ipPeer[4], ipPeerMac[6];
static volatile bool ipArpGot, ipEchoGot, ipUdpGot;
static uint8_t ipUdpData[64];
static volatile uint8_t ipUdpLength;

static uint16_t ipSum(const uint8_t *p, size_t n, uint32_t sum = 0)
{
  for (size_t i = 0; i + 1 < n; i += 2) sum += (uint32_t)(p[i] << 8 | p[i + 1]);
  if (n & 1) sum += (uint32_t)(p[n - 1] << 8);
  while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
  return (uint16_t)~sum;
}

static void netSendFrame(const uint8_t *frame, uint16_t length)
{
  static uint8_t ntb[12 + 16 + 4 + 128];
  const uint16_t padded = length < 60 ? 60 : length;
  memset(ntb, 0, sizeof ntb);
  const uint16_t total = (uint16_t)(32 + padded);
  memcpy(ntb, "NCMH", 4);
  ntb[4] = 12;
  ntb[6] = (uint8_t)netSeq;
  ntb[7] = (uint8_t)(netSeq++ >> 8);
  ntb[8] = (uint8_t)total;
  ntb[9] = (uint8_t)(total >> 8);
  ntb[10] = 12;
  memcpy(ntb + 12, "NCM0", 4);
  ntb[16] = 16;
  ntb[20] = 32;
  ntb[22] = (uint8_t)padded;
  memcpy(ntb + 32, frame, length);
  if (netOut) bulk(netOut, ntb, total, 2000);
}

/* A frame from the DUT: an ARP reply for ipPeer, an echo reply, a UDP datagram to port 40000. */
static void ipSeen(const uint8_t *f, uint16_t n)
{
  if (n >= 42 && f[12] == 0x08 && f[13] == 0x06 && f[21] == 2 && !memcmp(f + 28, ipPeer, 4))
  {
    memcpy(ipPeerMac, f + 22, 6);
    ipArpGot = true;
  }
  if (n >= 34 && f[12] == 0x08 && f[13] == 0x00 && !memcmp(f + 26, ipPeer, 4))
  {
    const uint8_t *ip = f + 14;
    const unsigned hl = (ip[0] & 15u) * 4u;
    const uint8_t *l4 = ip + hl;
    if (ip[9] == 1 && n >= 14 + hl + 8 && l4[0] == 0 && l4[4] == 0x50 && l4[5] == 0x49) ipEchoGot = true;
    if (ip[9] == 17 && n >= 14 + hl + 8 && l4[2] == (40000 >> 8) && l4[3] == (40000 & 255))
    {
      unsigned len = (unsigned)(l4[4] << 8 | l4[5]);
      len = len >= 8 ? len - 8 : 0;
      if (len > sizeof ipUdpData) len = sizeof ipUdpData;
      memcpy(ipUdpData, l4 + 8, len);
      ipUdpLength = (uint8_t)len;
      ipUdpGot = true;
    }
  }
}

static bool ipWait(volatile bool &flag, uint32_t ms)
{
  const uint32_t t0 = millis();
  while (!flag && millis() - t0 < ms) pump();
  return flag;
}

static bool ipParse(const char *&arg, uint8_t out[4])
{
  unsigned a, b, c, d;
  int used = 0;
  if (sscanf(arg, "%u.%u.%u.%u%n", &a, &b, &c, &d, &used) != 4) return false;
  out[0] = (uint8_t)a; out[1] = (uint8_t)b; out[2] = (uint8_t)c; out[3] = (uint8_t)d;
  arg += used;
  return true;
}

/* An IPv4 header for `proto` and `payload` bytes after it, from ipOwn to ipPeer. */
static void ipHeader(uint8_t *f, uint8_t proto, uint16_t payload)
{
  memcpy(f, ipPeerMac, 6);
  memcpy(f + 6, ipMac, 6);
  f[12] = 0x08; f[13] = 0x00;
  uint8_t *ip = f + 14;
  const uint16_t total = (uint16_t)(20 + payload);
  memset(ip, 0, 20);
  ip[0] = 0x45; ip[2] = (uint8_t)(total >> 8); ip[3] = (uint8_t)total; ip[8] = 64; ip[9] = proto;
  memcpy(ip + 12, ipOwn, 4);
  memcpy(ip + 16, ipPeer, 4);
  const uint16_t sum = ipSum(ip, 20);
  ip[10] = (uint8_t)(sum >> 8); ip[11] = (uint8_t)sum;
}

static void cmdIpPing(const char *arg)
{
  uint8_t f[14 + 28 + 32];
  if (!ipParse(arg, ipPeer)) { say("P IPPING 0 0 000000000000\n"); return; }
  ipArpGot = ipEchoGot = false;
  memset(f, 0xFF, 6);
  memcpy(f + 6, ipMac, 6);
  f[12] = 0x08; f[13] = 0x06;
  const uint8_t arp[8] = {0, 1, 8, 0, 6, 4, 0, 1};
  memcpy(f + 14, arp, 8);
  memcpy(f + 22, ipMac, 6);
  memcpy(f + 28, ipOwn, 4);
  memset(f + 32, 0, 6);
  memcpy(f + 38, ipPeer, 4);
  for (int i = 0; i < 3 && !ipArpGot; i++) {
    netSendFrame(f, 42);
    ipWait(ipArpGot, 500);
  }
  if (ipArpGot)
  {
    uint8_t *icmp = f + 34;
    memset(icmp, 0, 8 + 16);
    icmp[0] = 8; icmp[4] = 0x50; icmp[5] = 0x49; icmp[7] = 1;
    memcpy(icmp + 8, "Pico peer ping..", 16);
    const uint16_t sum = ipSum(icmp, 24);
    icmp[2] = (uint8_t)(sum >> 8); icmp[3] = (uint8_t)sum;
    ipHeader(f, 1, 24);
    for (int i = 0; i < 3 && !ipEchoGot; i++) {
      netSendFrame(f, 14 + 20 + 24);
      ipWait(ipEchoGot, 500);
    }
  }
  say("P IPPING %u %u ", ipArpGot ? 1 : 0, ipEchoGot ? 1 : 0);
  printHex(ipPeerMac, 6);
  say("\n");
}

static void cmdIpUdp(const char *arg)
{
  uint8_t f[14 + 20 + 8 + 64];
  unsigned port = 0;
  int used = 0;
  uint8_t data[64];
  unsigned n = 0;
  if (!ipParse(arg, ipPeer) || sscanf(arg, "%u%n", &port, &used) != 1) { say("P IPUDP 0 -\n"); return; }
  arg += used;
  while (*arg == ' ') arg++;
  for (; arg[0] && arg[1] && n < sizeof data; arg += 2) {
    unsigned v;
    if (sscanf(arg, "%2x", &v) != 1) break;
    data[n++] = (uint8_t)v;
  }
  uint8_t *udp = f + 34;
  udp[0] = (uint8_t)(40000 >> 8); udp[1] = (uint8_t)(40000 & 255);
  udp[2] = (uint8_t)(port >> 8); udp[3] = (uint8_t)port;
  udp[4] = 0; udp[5] = (uint8_t)(8 + n);
  udp[6] = udp[7] = 0;                               /* no checksum (IPv4 allows it) */
  memcpy(udp + 8, data, n);
  ipHeader(f, 17, (uint16_t)(8 + n));
  ipUdpGot = false;
  for (int i = 0; i < 3 && !ipUdpGot; i++) {
    netSendFrame(f, (uint16_t)(14 + 20 + 8 + n));
    ipWait(ipUdpGot, 500);
  }
  say("P IPUDP %u ", ipUdpGot ? 1 : 0);
  if (ipUdpGot && ipUdpLength) printHex(ipUdpData, ipUdpLength); else say("-");
  say("\n");
}

/* ------------------------------------------------------------ DFU */
static void cmdDfu()
{
  const int itf = findInterface(0xFE, 0x01);
  if (itf < 0)
  {
    rtt.println("P DFU 0 0");
    return;
  }
  /* DFU_DETACH, wTimeout 1000 ms. The device may leave before the status stage completes. */
  const xfer_result_t r = control(0x21, 0x00, 1000, (uint16_t)itf, nullptr, 0);
  say("P DFU 1 %u\n", r == XFER_RESULT_SUCCESS || r == XFER_RESULT_INVALID ? 1 : 0);
}

/* ------------------------------------------------------------ firmware update (usb-peer-firmware)
 * The test host sends an image in hex lines (fwclr, fwput) and the peer hands it to the DUT: by DFU 1.1 on its
 * DFU-mode interface (class 0xFE / 1 / protocol 2), or as sectors on its drive (WRITE(10)), the drive ended by an
 * eject (START STOP UNIT, LoEj). */
static uint8_t fwImage[96 * 1024];
static uint32_t fwLength;

static void cmdFwPut(const char *arg)
{
  char *hex = nullptr;
  const uint32_t at = strtoul(arg, &hex, 10);
  while (hex && *hex == ' ') hex++;
  const size_t n = at < sizeof fwImage ? parseHex(hex ? hex : "", fwImage + at, sizeof fwImage - at) : 0;
  if (n && at + n > fwLength) fwLength = at + n;
  say("P FWPUT %u %lu\n", n ? 1 : 0, (unsigned long)fwLength);
}

/* The DFU-mode interface and its functional descriptor's wTransferSize. */
static int dfuMode(uint16_t *transfer)
{
  int found = -1;
  bool in = false;
  *transfer = 0;
  walkConfig(config, configLength, [&](const uint8_t *d)
       {
         if (d[1] == TUSB_DESC_INTERFACE)
         {
           in = d[3] == 0 && d[5] == 0xFE && d[6] == 0x01 && d[7] == 0x02;
           if (in) found = d[2];
         }
         else if (in && d[1] == 0x21 && d[0] >= 7)
         {
           *transfer = (uint16_t)(d[5] | d[6] << 8);
           return false;
         }
         return true; });
  return found;
}

/* GETSTATUS: bStatus, bState; waits the bwPollTimeout it asks for. false when the request failed. */
static bool dfuStatus(int itf, uint8_t *status, uint8_t *state)
{
  static uint8_t s[6];
  uint32_t actual = 0;
  if (control(0xA1, 0x03, 0, (uint16_t)itf, s, 6, &actual, 5000) != XFER_RESULT_SUCCESS || actual != 6) return false;
  *status = s[0];
  *state = s[4];
  pause((uint32_t)s[1] | (uint32_t)s[2] << 8 | (uint32_t)s[3] << 16);
  return true;
}

static void cmdDfuInfo()
{
  uint16_t transfer = 0;
  const int itf = dfuMode(&transfer);
  say("P DFUINFO %d %u\n", itf, transfer);
}

static void cmdDfuDn(const char *arg)
{
  unsigned block = 0;
  unsigned long at = 0, len = 0;
  sscanf(arg, "%u %lu %lu", &block, &at, &len);
  uint16_t transfer = 0;
  const int itf = dfuMode(&transfer);
  uint8_t status = 0xFF, state = 0xFF;
  bool ok = itf >= 0 && at + len <= sizeof fwImage &&
            control(0x21, 0x01, (uint16_t)block, (uint16_t)itf, len ? fwImage + at : nullptr, (uint16_t)len, nullptr,
                    5000) == XFER_RESULT_SUCCESS;
  ok = ok && dfuStatus(itf, &status, &state);
  say("P DFUDN %u %u %u\n", ok ? 1 : 0, status, state);
}

static void cmdDfuSimple(const char *what)
{
  uint16_t transfer = 0;
  const int itf = dfuMode(&transfer);
  uint8_t status = 0xFF, state = 0xFF;
  bool ok = itf >= 0;
  if (ok && !strcmp(what, "st")) ok = dfuStatus(itf, &status, &state);
  else if (ok && !strcmp(what, "clr")) ok = control(0x21, 0x04, 0, (uint16_t)itf, nullptr, 0) == XFER_RESULT_SUCCESS;
  else if (ok) ok = control(0x21, 0x06, 0, (uint16_t)itf, nullptr, 0) == XFER_RESULT_SUCCESS;   /* abort */
  say("P DFU%s %u %u %u\n", !strcmp(what, "st") ? "ST" : !strcmp(what, "clr") ? "CLR" : "ABORT", ok ? 1 : 0, status,
      state);
}

static void cmdMscW(const char *arg)
{
  unsigned long lba = 0, at = 0, count = 0;
  sscanf(arg, "%lu %lu %lu", &lba, &at, &count);
  const bool fits = count && at + count * 512u <= sizeof fwImage;
  const bool ok = fits && mscWrite((uint32_t)lba, fwImage + at, (uint16_t)count);
  say("P MSCW %u %u\n", ok ? 1 : 0, mscStatus);
}

static void cmdMscEject()
{
  static msc_cbw_t cbw;
  memset(&cbw, 0, sizeof cbw);
  cbw.signature = MSC_CBW_SIGNATURE;
  cbw.tag = 0x54474A45;
  cbw.cmd_len = 6;
  cbw.command[0] = 0x1B;            /* START STOP UNIT */
  cbw.command[4] = 0x02;            /* LoEj, stop */
  mscStart();
  const bool ok = mscFinish(mscIdle() && tuh_msc_scsi_command(dev.address, &cbw, nullptr, mscDone, 0));
  say("P MSCEJ %u %u\n", ok ? 1 : 0, mscStatus);
}


/* The whole buffer by DFU: wTransferSize blocks, then the zero-length DNLOAD; stops at the first block whose
 * GETSTATUS is not OK / dfuDNLOAD-IDLE. */
static void cmdDfuAll()
{
  
  uint16_t transfer = 0;
  const int itf = dfuMode(&transfer);
  uint8_t status = 0xFF, state = 0xFF;
  unsigned blocks = 0;
  bool ok = itf >= 0 && transfer;
  for (uint32_t at = 0; ok && at < fwLength; at += transfer, blocks++)
  {
    const uint32_t n = fwLength - at < transfer ? fwLength - at : transfer;
    ok = control(0x21, 0x01, (uint16_t)blocks, (uint16_t)itf, fwImage + at, (uint16_t)n, nullptr, 5000) == XFER_RESULT_SUCCESS && dfuStatus(itf, &status, &state) && status == 0 && state == 5;
  }
  if (ok) ok = control(0x21, 0x01, (uint16_t)blocks, (uint16_t)itf, nullptr, 0, nullptr, 5000) == XFER_RESULT_SUCCESS && dfuStatus(itf, &status, &state);
  say("P DFUALL %u %u %u %u\n", ok ? 1 : 0, blocks, status, state);
}

/* UF2 blocks made here from the buffer's raw image (uf2conv.py's layout: 256 bytes a block at 0x08000000 + n x 256,
 * the family in the header, the last padded with 0xFF), written one a sector from `lba`: `count` of them (0: all),
 * last first when `reverse`. Stops at the first refused one. */
static void cmdUf2W(const char *arg)
{
  unsigned long lba = 0, family = 0, count = 0, reverse = 0;
  sscanf(arg, "%lu %lx %lu %lu", &lba, &family, &count, &reverse);
  const uint32_t total = (fwLength + 255u) / 256u;
  if (!count || count > total) count = total;
  static uint8_t b[512];
  unsigned written = 0;
  bool ok = total > 0;
  for (uint32_t k = 0; ok && k < count; k++)
  {
    const uint32_t n = reverse ? total - 1u - k : k;
    memset(b, 0, sizeof b);
    const uint32_t head[8] = {0x0A324655u, 0x9E5D5157u, 0x00002000u, 0x08000000u + n * 256u, 256u, n, total,
                              (uint32_t)family};
    memcpy(b, head, sizeof head);
    memset(b + 32, 0xFF, 256);
    const uint32_t at = n * 256u, left = fwLength - at;
    memcpy(b + 32, fwImage + at, left < 256u ? left : 256u);
    const uint32_t tail = 0x0AB16F30u;
    memcpy(b + 508, &tail, 4);
    ok = mscWrite((uint32_t)(lba + k), b, 1);
    if (ok) written++;
  }
  say("P UF2W %u %u %lu\n", ok ? 1 : 0, written, (unsigned long)total);
}

/* The buffer as it is, padded to whole sectors with 0xFF, from `lba` in 4 KiB writes. */
static void cmdRawAll(const char *arg)
{
  const uint32_t lba = strtoul(arg, nullptr, 10);
  uint32_t length = (fwLength + 511u) & ~511u;
  bool ok = length && length <= sizeof fwImage;
  if (ok) memset(fwImage + fwLength, 0xFF, length - fwLength);
  for (uint32_t at = 0; ok && at < length; at += 4096u)
  {
    const uint32_t n = length - at < 4096u ? length - at : 4096u;
    ok = mscWrite(lba + at / 512u, fwImage + at, (uint16_t)(n / 512u));
  }
  say("P RAWALL %u\n", ok ? 1 : 0);
}

/* ------------------------------------------------------------ commands */
static char line[1200];   /* fwput: 512 bytes of hex a line */
static size_t used;

static void run(char *cmd)
{
  char *arg = strchr(cmd, ' ');
  if (arg) *arg++ = '\0';
  else arg = cmd + strlen(cmd);
  if (!strcmp(cmd, "ping")) rtt.println("P PONG");
  else if (!strcmp(cmd, "dev")) cmdDev();
  else if (!strcmp(cmd, "cdc")) cmdCdc(arg);
  else if (!strcmp(cmd, "cdcbig")) cmdCdcBig(strtoul(arg, nullptr, 10));
  else if (!strcmp(cmd, "baud")) cmdBaud(strtoul(arg, nullptr, 10));
  else if (!strcmp(cmd, "hidv")) cmdHidv(arg);
  else if (!strcmp(cmd, "leds")) cmdLeds(strtoul(arg, nullptr, 0));
  else if (!strcmp(cmd, "midi"))
  {
    unsigned ch = 0, n = 0, v = 0;
    sscanf(arg, "%u %u %u", &ch, &n, &v);
    const uint8_t p[4] = {0x09, (uint8_t)(0x90 | (ch & 15)), (uint8_t)n, (uint8_t)v};
    const bool ok = midiIndex >= 0 && tuh_midi_packet_write_n((uint8_t)midiIndex, p, 4) == 4;
    if (ok) tuh_midi_write_flush((uint8_t)midiIndex);
    say("P MIDI_SENT %u\n", ok ? 1 : 0);
  }
  else if (!strcmp(cmd, "net")) cmdNet();
  else if (!strcmp(cmd, "netsend")) cmdNetSend();
  else if (!strcmp(cmd, "netstat")) say("P NETRX %lu %lu\n", (unsigned long)netFrames, (unsigned long)netOurs);
  else if (!strcmp(cmd, "ipping")) cmdIpPing(arg);
  else if (!strcmp(cmd, "ipudp")) cmdIpUdp(arg);
  else if (!strcmp(cmd, "vend")) cmdVend(arg);
  else if (!strcmp(cmd, "vhalt")) cmdVhalt(arg);
  else if (!strcmp(cmd, "vreq")) cmdVreq();
  else if (!strcmp(cmd, "vreqout")) cmdVreqOut(arg);
  else if (!strcmp(cmd, "vlost")) cmdVlost(arg);
  else if (!strcmp(cmd, "vtwice")) cmdVtwice(arg);
  else if (!strcmp(cmd, "vbtwice")) cmdVbtwice(arg);
  else if (!strcmp(cmd, "hididle")) cmdHidIdle(arg);
  else if (!strcmp(cmd, "msc")) cmdMsc();
  else if (!strcmp(cmd, "mscraw")) cmdMscRaw(strtoul(arg, nullptr, 10));
  else if (!strcmp(cmd, "mscwrite")) cmdMscWrite(arg);
  else if (!strcmp(cmd, "mscread")) cmdMscRead();
  else if (!strcmp(cmd, "msctur")) cmdMscTur();
  else if (!strcmp(cmd, "mscblk")) cmdMscBlocks(arg);
  else if (!strcmp(cmd, "ccid")) cmdCcid();
  else if (!strcmp(cmd, "apdu")) cmdApdu(arg);
  else if (!strcmp(cmd, "dfu")) cmdDfu();
  else if (!strcmp(cmd, "fwclr")) { fwLength = 0; say("P FWCLR %u\n", (unsigned)sizeof fwImage); }
  else if (!strcmp(cmd, "fwput")) cmdFwPut(arg);
  else if (!strcmp(cmd, "dfuinfo")) cmdDfuInfo();
  else if (!strcmp(cmd, "dfudn")) cmdDfuDn(arg);
  else if (!strcmp(cmd, "dfust")) cmdDfuSimple("st");
  else if (!strcmp(cmd, "dfuclr")) cmdDfuSimple("clr");
  else if (!strcmp(cmd, "dfuabort")) cmdDfuSimple("abort");
  else if (!strcmp(cmd, "mscw")) cmdMscW(arg);
  else if (!strcmp(cmd, "mscej")) cmdMscEject();
  else if (!strcmp(cmd, "dfuall")) cmdDfuAll();
  else if (!strcmp(cmd, "uf2w")) cmdUf2W(arg);
  else if (!strcmp(cmd, "rawall")) cmdRawAll(arg);
  else if (!strcmp(cmd, "cdcports"))
  {
    unsigned n = 0;
    for (bool m : cdcMounted) n += m ? 1 : 0;
    say("P CDCPORTS %u\n", n);
  }
  else if (!strcmp(cmd, "cdcn")) cmdCdcN(arg);
  else if (!strcmp(cmd, "cdcline")) cmdCdcLine(arg);
  else if (!strcmp(cmd, "cdcctl")) cmdCdcCtl(arg);
  else if (!strcmp(cmd, "reset"))
  {
    netFrames = netOurs = 0;
    rtt.println("P RESET");
  }
  else say("P UNKNOWN %s\n", cmd);
}

void setup()
{
  USBHost.begin(0);
  cdc.begin(115200);
  rtt.println("P READY");
}

void loop()
{
  pump();
  {
    const uint8_t a = dev.address ? dev.address : mounted;
    if (a && !tuh_connected(a)) gone(a);
  }
  if (!dev.announced)
  {
    /* Announced at tuh_mount_cb, when every driver has set its interface up. A device configured for 1 s
     * without it is announced too: TinyUSB's MSC driver repeats TEST UNIT READY until a medium is ready and
     * holds tuh_mount_cb back until then. Not sooner - the drivers' own control requests (GET_MAX_LUN,
     * SET_LINE_CODING) run right after the configuration, and one of ours in between left the MSC driver
     * never mounted (its request refused as busy). */
    static uint32_t configuredSince;
    static uint8_t configured;
    uint8_t now = 0;
    for (uint8_t a = 1; !now && a <= CFG_TUH_DEVICE_MAX; a++)
      if (tuh_mounted(a)) now = a;
    if (now != configured)
    {
      configured = now;
      configuredSince = millis();
    }
    if (!mounted && configured && millis() - configuredSince >= 1000) mounted = configured;
    if (mounted) announce();
  }
  while (rtt.available())
  {
    const char c = (char)rtt.read();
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
}

/* The device at daddr left: from tuh_umount_cb, or from loop() for a device that never got tuh_mount_cb (TinyUSB
 * calls tuh_umount_cb only after tuh_mount_cb, which its MSC driver holds back while no medium is ready). */
static void gone(uint8_t daddr)
{
  if (!daddr || (daddr != dev.address && daddr != mounted)) return;
  say("P DISCONNECTED %u %04x %04x\n", daddr, dev.vid, dev.pid);
  mounted = 0;
  dev = Device{};
  configLength = 0;
  vendorIn = vendorOut = ccidIn = ccidOut = netIn = netOut = 0;
  midiIndex = cdcIndex = -1;
  for (auto &h : hids) h = HidInstance{};
}

/* ------------------------------------------------------------ TinyUSB callbacks */
extern "C" {
void tuh_mount_cb(uint8_t daddr)
{
  if (!mounted) mounted = daddr;
}

void tuh_umount_cb(uint8_t daddr) { gone(daddr); }


void tuh_cdc_mount_cb(uint8_t idx)
{
  if (idx < CFG_TUH_CDC) cdcMounted[idx] = true;
  if (cdcIndex < 0)
  {
    cdc.mount(idx);
    cdcIndex = idx;
  }
}

void tuh_cdc_umount_cb(uint8_t idx)
{
  if (idx < CFG_TUH_CDC) cdcMounted[idx] = false;
  if (idx == cdcIndex)
  {
    cdc.umount(idx);
    cdcIndex = -1;
  }
}

void tuh_hid_mount_cb(uint8_t daddr, uint8_t idx, const uint8_t *desc, uint16_t len)
{
  if (idx >= CFG_TUH_HID) return;
  hids[idx] = HidInstance{};
  hids[idx].used = true;
  hids[idx].count = tuh_hid_parse_report_descriptor(hids[idx].info, 8, desc, len);
  tuh_hid_receive_report(daddr, idx);
}

void tuh_hid_umount_cb(uint8_t, uint8_t idx)
{
  if (idx < CFG_TUH_HID) hids[idx] = HidInstance{};
}

void tuh_hid_report_received_cb(uint8_t daddr, uint8_t idx, const uint8_t *report, uint16_t len)
{
  if (idx < CFG_TUH_HID && len)
  {
    HidInstance &h = hids[idx];
    uint8_t id = 0;
    if (h.count > 1 || (h.count == 1 && h.info[0].report_id))
    {
      id = report[0];
      report++;
      len--;
    }
    const tuh_hid_report_info_t *r = reportOf(idx, id);
    if (r && r->usage_page == HID_USAGE_PAGE_DESKTOP && r->usage == HID_USAGE_DESKTOP_KEYBOARD && len == 8)
      keyboard(h, report, len);
    else if (r && r->usage_page == 0xFF00)
    {
      hidVendorInputs++;
      say("P HIDVIN ");
      printHex(report, len);
      say("\n");
    }
    else
    {
      say("P HIDIN %u %02x", idx, id);
      printHex(report, len);
      say("\n");
    }
  }
  tuh_hid_receive_report(daddr, idx);
}

void tuh_hid_set_report_complete_cb(uint8_t, uint8_t, uint8_t, uint8_t, uint16_t len)
{
  setReportLength = len;
  setReportDone = true;
}

void tuh_msc_mount_cb(uint8_t daddr) { say("P NOTE MSC mounted %u\n", daddr); }

void tuh_msc_umount_cb(uint8_t daddr) { say("P NOTE MSC unmounted %u\n", daddr); }

void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *) { midiIndex = idx; }

void tuh_midi_umount_cb(uint8_t) { midiIndex = -1; }

void tuh_midi_rx_cb(uint8_t idx, uint32_t)
{
  uint8_t p[4];
  while (tuh_midi_packet_read_n(idx, p, 4) == 4)
    say("P MIDI %u %02x %u %u\n", p[0] & 0x0F, p[1], p[2], p[3]);
}
}
