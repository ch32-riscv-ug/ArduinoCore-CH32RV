/* USB device contracts (tests/instrumented/usb). The DUT is a composite
 * device - CDC, a keyboard and a vendor HID merged into one HID interface,
 * MIDI, a USB network adapter (NCM) and the default DFU runtime - named after this build, and the test
 * host drives it over USB while the debug-probe console (DMSEQ) carries the
 * commands that need the DUT's side:
 *
 *   ready <nonce>   READY <nonce> <build id> <USB started 0/1> <last error>
 *   keys            the keyboard types "ab"   -> KEYS 1 / KEYS 0
 *   leds            LEDS <keyboard output reports by onOutputReport()> <by its listener> <the last LEDs>
 *                   <vendor output reports by the vendor's listener>
 *   midilisten      MIDILISTEN <packets by onPacket()> <by its listener>
 *   clash           end(), then a custom HID whose descriptor declares report ID 1 (the keyboard's) joins the
 *                   shared interface: CLASH <begin() 0/1> <its error> <begin() 0/1 with that class on an
 *                   interface of its own>   (the device stays so)
 *   replug          end() then begin(): the host sees an unplug and a plug
 *   mounts          MOUNTS <times the host configured the device>
 *   power           POWER <suspended() 0/1> <suspends> <resumes> <remoteWakeupEnabled() at the last suspend>
 *                   (the bus events through addBusEventListener())
 *   wake            WAKE <remoteWakeup() 0/1>   (refused unless suspended with remote wakeup enabled)
 *   net             NET <frames received> <MAC as 12 hex digits>
 *   netsend         one broadcast frame (EtherType 0x88B5) -> NETSEND 1 / 0
 *   cdcmode fifo|direct   CDCMODE <mode> <direct transfers completed>: how
 *                   the CDC echo goes - read() / write() through the FIFOs (the
 *                   default), or onRxData() handing each OUT transfer over and
 *                   writeDirect() sending it back
 *
 * Over USB, without a command: CDC echoes every byte, a vendor output report
 * comes back as an input report with its first byte incremented, and a MIDI
 * packet comes back with its note raised by 12, from onPacket() (rxMode
 * Callback; the MIDI receive queue is one event: the rest of a USB packet
 * waits in the endpoint's buffer). */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <CH32RVUsbDevice.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

CH32RVUsbDeviceHidKeyboard keyboard;
CH32RVUsbDeviceHidVendor vendor;
CH32RVUsbDeviceMidi midi;
CH32RVUsbDeviceNet net;

static CH32RVUsbDeviceConfig config;
static uint8_t vendorData[63];
static uint16_t vendorLength;
static volatile bool vendorPending;
static volatile uint32_t netFrames;
static uint32_t mounts;
static bool wasMounted;
static char line[80];
static uint8_t used;

/* The CDC echo through onRxData() and writeDirect(): one transfer at a time. */
static uint8_t cdcEcho[64];
static volatile bool cdcEchoBusy;
static uint32_t cdcDirectDone;
static bool cdcDirect;

static void cdc_rx(const uint8_t *data, size_t length)
{
    if (cdcEchoBusy || length > sizeof cdcEcho) {
        return;
    }
    memcpy(cdcEcho, data, length);
    cdcEchoBusy = (bool)SerialUSB.writeDirect(cdcEcho, length);
}

/* The keyboard's onOutputReport() is set after its listener (on*() then replaces only its own); the vendor's
 * listener sits beside its onOutputReport(). */
static uint32_t keyboardOutputs[2], vendorListened, midiPackets[2];
static uint8_t lastLeds;

/* Suspends and resumes as a bus event listener sees them, and whether the host had enabled remote wakeup. */
static uint32_t suspends, resumes;
static bool wakeupEnabled;

static void reply(const char *command)
{
    if (strncmp(command, "ready ", 6) == 0) {
        CONSOLE.print("READY ");
        CONSOLE.print(command + 6);
        CONSOLE.print(' ');
        CONSOLE.print(BENCH_BUILD_ID);
        CONSOLE.print(' ');
        CONSOLE.print(USBDevice.started() ? 1 : 0);
        CONSOLE.print(' ');
        CONSOLE.println(USBDevice.lastErrorName());
    } else if (strcmp(command, "keys") == 0) {
        CONSOLE.print("KEYS ");
        CONSOLE.println(keyboard.write("ab", 0) ? 1 : 0);
    } else if (strcmp(command, "leds") == 0) {
        CONSOLE.printf("LEDS %lu %lu %u %lu\r\n", (unsigned long)keyboardOutputs[0], (unsigned long)keyboardOutputs[1],
                       lastLeds, (unsigned long)vendorListened);
    } else if (strcmp(command, "midilisten") == 0) {
        CONSOLE.printf("MIDILISTEN %lu %lu\r\n", (unsigned long)midiPackets[0], (unsigned long)midiPackets[1]);
    } else if (strcmp(command, "clash") == 0) {
        static const uint8_t declaresOne[] = {
            0x06, 0x12, 0xFF, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x02, 0x15, 0x00, 0x26, 0xFF, 0x00,
            0x75, 0x08, 0x95, 0x02, 0x81, 0x02, 0xC0,
        };
        USBDevice.end();
        delay(1000);                 /* longer than a hub's status poll */
        static CH32RVUsbDeviceHidCustom clash(USBDevice, declaresOne, sizeof declaresOne, 8);
        const bool merged = USBDevice.begin(config);
        const char *error = USBDevice.lastErrorName();
        if (USBDevice.started()) {
            USBDevice.end();
        }
        clash.enableOwnInterface(true);
        const bool own = USBDevice.begin(config);
        CONSOLE.printf("CLASH %d %s %d\r\n", merged ? 1 : 0, error, own ? 1 : 0);
    } else if (strcmp(command, "replug") == 0) {
        USBDevice.end();
        delay(1000);                 /* longer than a hub's status poll */
        CONSOLE.print("REPLUG ");
        CONSOLE.println(USBDevice.begin(config) ? 1 : 0);
    } else if (strcmp(command, "power") == 0) {
        CONSOLE.printf("POWER %d %lu %lu %d\r\n", USBDevice.suspended() ? 1 : 0, (unsigned long)suspends,
                       (unsigned long)resumes, wakeupEnabled ? 1 : 0);
    } else if (strcmp(command, "wake") == 0) {
        CONSOLE.print("WAKE ");
        CONSOLE.println(USBDevice.remoteWakeup() ? 1 : 0);
    } else if (strcmp(command, "mounts") == 0) {
        CONSOLE.print("MOUNTS ");
        CONSOLE.println((unsigned long)mounts);
    } else if (strcmp(command, "net") == 0) {
        static const char hex[] = "0123456789ABCDEF";
        CONSOLE.print("NET ");
        CONSOLE.print((unsigned long)netFrames);
        CONSOLE.print(' ');
        for (uint8_t i = 0; i < 6; i++) {
            CONSOLE.print(hex[net.macAddress()[i] >> 4]);
            CONSOLE.print(hex[net.macAddress()[i] & 15]);
        }
        CONSOLE.println();
    } else if (strcmp(command, "netsend") == 0) {
        static uint8_t frame[60];
        memset(frame, 0xFF, 6);
        memcpy(frame + 6, net.macAddress(), 6);
        frame[11] ^= 1;
        frame[12] = 0x88;
        frame[13] = 0xB5;
        memcpy(frame + 14, "CH32RV usb-contract", 19);
        CONSOLE.print("NETSEND ");
        CONSOLE.println(net.sendFrame(frame, sizeof frame, 500) ? 1 : 0);
    } else if (strncmp(command, "cdcmode ", 8) == 0) {
        cdcDirect = strcmp(command + 8, "direct") == 0;
        if (cdcDirect) {
            SerialUSB.onDirectTxComplete([](const CH32RVUsbTransferResult &result) {
                if (result.status == CH32RVUsbTransferStatus::Success) {
                    cdcDirectDone++;
                }
                cdcEchoBusy = false;
            });
            SerialUSB.onRxData(cdc_rx);
        } else {
            SerialUSB.onRxData(nullptr);
            SerialUSB.onDirectTxComplete(nullptr);
        }
        CONSOLE.print("CDCMODE ");
        CONSOLE.print(cdcDirect ? "direct " : "fifo ");
        CONSOLE.println((unsigned long)cdcDirectDone);
    } else {
        CONSOLE.println("ERROR COMMAND");
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    CONSOLE.print("STARTUP ");  // a restart in the middle of a test shows (run_hardware.py)
    CONSOLE.println(CH32RV.getResetReasonName());
    CH32RVUsbMidiConfig midiConfig = midi.configuration();
    midiConfig.rxPackets = 1;
    midiConfig.rxMode = CH32RVUsbMidiRxMode::Callback;   /* onPacket() echoes; its listener counts beside it */
    midi.configure(midiConfig);
    midi.onPacket([](const CH32RVUsbDeviceMidiPacket &p) {
        CH32RVUsbDeviceMidiPacket echo = p;
        echo.byte2 = (uint8_t)(echo.byte2 + 12);
        midi.writePacket(echo);
        midiPackets[0]++;
    });
    midi.addPacketListener([](const CH32RVUsbDeviceMidiPacket &) { midiPackets[1]++; });
    vendor.onOutputReport([](const CH32RVUsbDeviceHidReport &report) {
        vendorLength = report.length > sizeof vendorData ? sizeof vendorData : report.length;
        memcpy(vendorData, report.data, vendorLength);
        vendorData[0]++;
        vendorPending = true;
    });
    vendor.addOutputReportListener([](const CH32RVUsbDeviceHidReport &) { vendorListened++; });
    keyboard.addOutputReportListener([](const CH32RVUsbDeviceHidKeyboardOutputReport &) { keyboardOutputs[1]++; });
    keyboard.onOutputReport([](const CH32RVUsbDeviceHidKeyboardOutputReport &r) {
        lastLeds = r.leds;
        keyboardOutputs[0]++;
    });
    net.onFrame([](const uint8_t *, size_t) { netFrames++; });
    config.product = "CH32RV usb-contract " BENCH_BUILD_ID;
    config.selfPowered = true;       /* the bench powers the DUT; VBUS is not used */
    config.remoteWakeupSupported = true;   /* usb-peer-power: a CH32RV host suspends the bus and the DUT wakes it */
    USBDevice.addBusEventListener([](CH32RVUsbBusEvent e) {
        if (e == CH32RVUsbBusEvent::Suspended) {
            suspends++;
            wakeupEnabled = USBDevice.remoteWakeupEnabled();
        } else if (e == CH32RVUsbBusEvent::Resumed) {
            resumes++;
        }
    });
#ifdef USB_TEST_CONTROLLER
    config.controller = USB_TEST_CONTROLLER;   /* run_hardware.py: the controller the record's usb names */
#endif
    USBDevice.begin(config);
}

void loop()
{
    deliverEvents();   /* the callbacks set in setup() run here */
    const bool mounted = USBDevice.ready();
    if (mounted && !wasMounted) {
        mounts++;
    }
    wasMounted = mounted;
    while (SerialUSB.available()) {
        SerialUSB.write(SerialUSB.read());
    }
    if (vendorPending) {
        vendorPending = false;
        vendor.sendInput(vendorData, vendorLength);
    }
    while (CONSOLE.available()) {
        const int c = CONSOLE.read();
        if (c == '\n') {
            line[used] = 0;
            if (used) {
                reply(line);
            }
            used = 0;
        } else if (c != '\r' && used < sizeof line - 1) {
            line[used++] = (char)c;
        }
    }
}
