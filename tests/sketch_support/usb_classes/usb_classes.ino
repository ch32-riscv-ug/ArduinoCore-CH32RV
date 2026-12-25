/* USB device contracts, second set (tests/instrumented/usb): the classes that
 * do not fit beside usb_contracts' on X035's seven endpoints - vendor bulk
 * with WebUSB and the Microsoft OS 2.0 descriptors, mass storage (a FAT RAM
 * disk) and a smart card reader - with the default DFU runtime.
 *
 *   ready <nonce>   READY <nonce> <build id> <USB started 0/1> <last error>
 *   file            FILE <size> <first line of HOST.TXT>, or FILE NONE
 *   card            CARD <present 0/1> <powered 0/1> <APDUs answered>
 *   ccidsize        CCIDSIZE <messageCapacity()> <dwMaxCCIDMessageLength> <bulk OUT
 *                   wMaxPacketSize> <USBDevice.maxPacketSize()>, the middle two from the
 *                   configuration descriptor in use, the last the controller's largest
 *   events          EVENTS <configured> <resets> <observed requests> <ACKs>
 *                   <configuration length> <VID:PID from deviceDescriptor()>
 *                   <HID report length> - onBusEvent(), onAnyControlRequest()
 *                   and the descriptor getters
 *   vmode fifo|direct   VMODE <mode> <direct transfers completed> <peeks that matched
 *                   the next byte read> <peeks that did not>: how the
 *                   vendor bulk echo goes - read() / write() through the class
 *                   FIFOs (the default), or onRxData() handing each OUT
 *                   transfer over and writeDirect() sending it back, its
 *                   completion counted by a capturing onDirectTxComplete() lambda
 *   vborrow         VBORROW <configure() 0/1> <begin() 0/1>: restart the device with
 *                   the vendor in rxMode Borrowed; the echo then lands in
 *                   readDirect()'s buffer and goes back with writeDirect()
 *   vcancel         VCANCEL <cancelDirectRx() 0/1> <again 0/1> <stale id 0/1>
 *                   <cancelled results> <echoes>: cancel the posted receive
 *                   (it comes back Cancelled before the call returns, so a
 *                   repeat is false; after a new post the old id is false too)
 *   detachend       DETACHEND: the next DFU_DETACH is accepted and, once
 *                   onAnyControlRequest() has seen its ACK, loop() calls
 *                   USBDevice.end(); the device still leaves for
 *                   the factory bootloader (DETACHEND RETURNED if end() came back)
 *
 * The vendor interface is 0xFF / 0x4F / 0x45 (setInterfaceProtocol()).
 * Over USB, without a command: vendor bulk echoes every byte; vendor request
 * 0x10 (IN) answers "CH32"; the FAT disk holds README.TXT; the card answers
 * an APDU with its bytes reversed followed by 90 00. */
#include <Arduino.h>
#include <CH32RV.h>
#include "bench_console.h"
#include <CH32RVUsbDevice.h>
#include <string.h>

#ifndef BENCH_BUILD_ID
#error BENCH_BUILD_ID must identify this compilation
#endif

CH32RVUsbDeviceVendor vendor;
CH32RVUsbDeviceMsc msc;
CH32RVUsbDeviceCcid ccid;
CH32RVUsbDeviceDfuRuntime dfu;   /* refuses every DFU_DETACH, until `detachend` */
static uint32_t detachRefused;
static bool detachAccept;
static bool detachAcked;

static uint8_t storage[20 * 512];   /* X035 has 20 KB of RAM */
CH32RVUsbDeviceMscFatRamDisk disk(storage, sizeof storage);

/* "pull": the medium is taken out once the first block of the next read has
 * been read - in the middle of a READ(10) of two blocks or more. */
static uint32_t pulledReads;   /* readThenPull() calls: none comes after the medium went */

static int32_t readThenPull(uint32_t lba, uint32_t offset, void *buffer, uint32_t size)
{
    pulledReads++;
    /* The first block only: a larger buffer (H417) asks for both blocks in one call, and the medium would go after
     * the whole READ(10) instead of in its middle (2026-11-20). */
    const uint32_t first = 512u - offset % 512u;
    const int32_t n = disk.read(lba, offset, buffer, size < first ? size : first);
    msc.mediaPresent(false);
    return n;
}

static const uint8_t atr[] = {0x3B, 0x8A, 0x80, 0x01, 'C', 'H', '3', '2', 'R', 'V', 'C', 'C', 'I', 'D', 0x00};
static CH32RVUsbDeviceConfig config;
static char line[80];
static uint8_t used;

/* The direct echo: one OUT transfer at a time, back as one IN transfer. */
static uint32_t configuredEvents, resetEvents, observed, acks;

static uint8_t echo[64];
static volatile bool echoBusy;
static uint32_t directDone;
static uint32_t peeksMatched, peeksMissed;   /* peek() against the byte read() returned next */
static bool directMode;
static bool borrowMode, posted;
static uint8_t landing[CH32RV_USB_MAX_PACKET];   /* readDirect(): whole packets of the link's speed (512 at high speed) */
static uint32_t borrowCancelled, borrowEchoes, postedId;

static void borrowed_rx(const CH32RVUsbTransferResult &result)
{
    posted = false;
    if (result.status == CH32RVUsbTransferStatus::Cancelled) {
        borrowCancelled++;
    } else if (result.status == CH32RVUsbTransferStatus::Success && result.actualBytes &&
               result.actualBytes <= sizeof echo && !echoBusy) {
        memcpy(echo, landing, result.actualBytes);
        echoBusy = (bool)vendor.writeDirect(echo, result.actualBytes);
        borrowEchoes++;
    }
}

static void post()
{
    if (borrowMode && !posted && vendor.mounted()) {
        const CH32RVUsbTransferSubmission s = vendor.readDirect(landing, sizeof landing);
        posted = (bool)s;
        postedId = s.id;
    }
}

static void direct_rx(const uint8_t *data, size_t length)
{
    if (echoBusy || length > sizeof echo) {
        return;                                     /* the host sends one packet and waits for it */
    }
    memcpy(echo, data, length);
    echoBusy = (bool)vendor.writeDirect(echo, length);
}

static void set_mode(bool direct)
{
    directMode = direct;
    if (direct) {
        uint32_t *done = &directDone;
        vendor.onDirectTxComplete([done](const CH32RVUsbTransferResult &result) {
            if (result.status == CH32RVUsbTransferStatus::Success) {
                (*done)++;
            }
            echoBusy = false;
        });
        vendor.onRxData(direct_rx);
    } else {
        vendor.onRxData(nullptr);
        vendor.onDirectTxComplete(nullptr);
    }
}

/* 0x10 answers "CH32"; 0x11 takes up to sizeof vendorData bytes from the host,
 * refused at stage DATA when the first is 0xEE; 0x12 gives them back. */
static bool vendorRequest(const CH32RVUsbDeviceVendorControlRequest &request)
{
    static const char answer[] = "CH32";
    static uint8_t vendorData[100];
    static uint16_t vendorLength;
    if (request.bRequest == 0x11 && !(request.bmRequestType & 0x80)) {
        if (request.stage == CH32RV_USB_DEVICE_CONTROL_STAGE_SETUP) {
            vendorLength = 0;
            return vendor.sendControlResponse(request, vendorData, sizeof vendorData);
        }
        if (request.stage == CH32RV_USB_DEVICE_CONTROL_STAGE_DATA) {
            return vendorData[0] != 0xEE;
        }
        vendorLength = request.actualBytes;
        return true;
    }
    if (request.bRequest == 0x12 && (request.bmRequestType & 0x80)) {
        return request.stage != CH32RV_USB_DEVICE_CONTROL_STAGE_SETUP
               || vendor.sendControlResponse(request, vendorData, vendorLength);
    }
    if (request.bRequest != 0x10) {
        return false;
    }
    if (request.stage != CH32RV_USB_DEVICE_CONTROL_STAGE_SETUP) {
        return true;
    }
    return vendor.sendControlResponse(request, answer, 4);
}

static size_t apdu(const uint8_t *in, size_t length, uint8_t *out, size_t capacity)
{
    if (length + 2 > capacity) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        out[i] = in[length - 1 - i];
    }
    out[length] = 0x90;
    out[length + 1] = 0x00;
    return length + 2;
}

/* slow <us>: loop() stays away from the USB task this long each time round, so a request's last completion and the
 * next request's SETUP are both waiting when the task comes back. */
static uint32_t slowUs;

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
    } else if (strcmp(command, "file") == 0) {
        static uint8_t text[64];
        const size_t n = disk.readFile("HOST.TXT", text, sizeof text - 1);
        if (!disk.exists("HOST.TXT")) {
            CONSOLE.println("FILE NONE");
            return;
        }
        text[n] = 0;
        char *eol = strpbrk((char *)text, "\r\n");
        if (eol) {
            *eol = 0;
        }
        CONSOLE.print("FILE ");
        CONSOLE.print((unsigned)disk.fileSize("HOST.TXT"));
        CONSOLE.print(' ');
        CONSOLE.println((const char *)text);
    } else if (strncmp(command, "media ", 6) == 0) {
        msc.onRead(nullptr);                     /* back to the disk */
        msc.mediaPresent(command[6] == '1');
        CONSOLE.print("MEDIA ");
        CONSOLE.println(msc.mediaPresent() ? 1 : 0);
    } else if (strcmp(command, "pull") == 0) {
        msc.onRead(readThenPull);
        pulledReads = 0;
        CONSOLE.println("PULL");
    } else if (strcmp(command, "pulled") == 0) {
        CONSOLE.print("PULLED ");
        CONSOLE.println((unsigned long)pulledReads);
    } else if (strcmp(command, "detach") == 0) {
        CONSOLE.print("DETACH ");
        CONSOLE.println((unsigned long)detachRefused);
    } else if (strcmp(command, "detachend") == 0) {
        detachAccept = true;
        CONSOLE.println("DETACHEND");
    } else if (strcmp(command, "card") == 0) {
        CONSOLE.print("CARD ");
        CONSOLE.print(ccid.cardPresent() ? 1 : 0);
        CONSOLE.print(' ');
        CONSOLE.print(ccid.cardPowered() ? 1 : 0);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)ccid.apduCount());
    } else if (strcmp(command, "ccidsize") == 0) {
        /* The CCID class descriptor (0x21, 54 bytes) and the first bulk OUT
         * endpoint after it. */
        const uint8_t *cfg = USBDevice.configurationDescriptor(0);
        const uint16_t cfgLen = cfg ? (uint16_t)(cfg[2] | cfg[3] << 8) : 0;
        uint32_t maxMessage = 0;
        uint16_t outPacket = 0;
        for (uint16_t i = 0; cfg && i + 2 <= cfgLen && cfg[i]; i += cfg[i]) {
            const uint8_t *d = cfg + i;
            if (d[1] == 0x21 && d[0] == 54) {
                maxMessage = d[44] | (uint32_t)d[45] << 8 | (uint32_t)d[46] << 16 | (uint32_t)d[47] << 24;
            } else if (maxMessage && !outPacket && d[1] == 5 && !(d[2] & 0x80) && (d[3] & 3) == 2) {
                outPacket = (uint16_t)(d[4] | d[5] << 8);
            }
        }
        CONSOLE.print("CCIDSIZE ");
        CONSOLE.print((unsigned long)ccid.messageCapacity());
        CONSOLE.print(' ');
        CONSOLE.print((unsigned long)maxMessage);
        CONSOLE.print(' ');
        CONSOLE.print(outPacket);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)USBDevice.maxPacketSize());
    } else if (strncmp(command, "slow ", 5) == 0) {
        slowUs = strtoul(command + 5, nullptr, 10);
        CONSOLE.print("SLOW ");
        CONSOLE.println(slowUs);
    } else if (strcmp(command, "events") == 0) {
        const uint8_t *cfg = USBDevice.configurationDescriptor(0);
        const uint16_t cfgLen = cfg ? (uint16_t)(cfg[2] | cfg[3] << 8) : 0;
        const uint8_t *dev = USBDevice.deviceDescriptor();
        CONSOLE.printf("EVENTS %lu %lu %lu %lu %u %04x:%04x %u\r\n", (unsigned long)configuredEvents,
                           (unsigned long)resetEvents, (unsigned long)observed, (unsigned long)acks, cfgLen,
                           dev ? (unsigned)(dev[8] | dev[9] << 8) : 0u, dev ? (unsigned)(dev[10] | dev[11] << 8) : 0u,
                           USBDevice.hidReportDescriptorLength());
    } else if (strncmp(command, "vmode ", 6) == 0) {
        set_mode(strcmp(command + 6, "direct") == 0);
        CONSOLE.print("VMODE ");
        CONSOLE.print(directMode ? "direct " : "fifo ");
        CONSOLE.print((unsigned long)directDone);
        CONSOLE.print(' ');
        CONSOLE.print((unsigned long)peeksMatched);
        CONSOLE.print(' ');
        CONSOLE.println((unsigned long)peeksMissed);
    } else if (strcmp(command, "vborrow") == 0) {
        USBDevice.end();
        CH32RVUsbBulkStreamConfig c;
        c.rxMode = CH32RVUsbBulkRxMode::Borrowed;
        const bool configured = vendor.configure(c);
        set_mode(true);
        vendor.onRxData(nullptr);
        vendor.onDirectRxComplete(borrowed_rx);
        borrowMode = true;
        posted = false;
        CONSOLE.printf("VBORROW %d %d\r\n", configured ? 1 : 0, USBDevice.begin(config) ? 1 : 0);
    } else if (strcmp(command, "vcancel") == 0) {
        post();
        const uint32_t id = postedId;
        const bool first = posted && vendor.cancelDirectRx(id);
        const bool again = vendor.cancelDirectRx(id);
        post();
        const bool stale = vendor.cancelDirectRx(id);
        CONSOLE.printf("VCANCEL %d %d %d %lu %lu\r\n", first ? 1 : 0, again ? 1 : 0, stale ? 1 : 0,
                           (unsigned long)borrowCancelled, (unsigned long)borrowEchoes);
    } else {
        CONSOLE.println("ERROR COMMAND");
    }
}

void setup()
{
    CONSOLE_BEGIN(115200);
    CONSOLE.print("STARTUP ");  // a restart in the middle of a test shows (run_hardware.py)
    CONSOLE.println(CH32RV.getResetReasonName());
    disk.format("CONTRACT");
    disk.addTextFile("README.TXT", "CH32RV usb-classes " BENCH_BUILD_ID "\r\n");
    msc.vendorID("CH32RV");
    msc.productID("usb-classes");
    msc.mediaPresent(true);
    disk.attach(msc);
    dfu.onDetach([]() {
        if (detachAccept) {
            return true;
        }
        detachRefused++;
        return false;
    });
    ccid.onApdu(apdu);
    ccid.insertCard(atr, sizeof atr);
    vendor.onControlRequest(vendorRequest);
    vendor.setInterfaceProtocol(0x4F, 0x45);
    config.product = "CH32RV usb-classes " BENCH_BUILD_ID;
    config.selfPowered = true;
#ifdef USB_TEST_CONTROLLER
    config.controller = USB_TEST_CONTROLLER;   /* run_hardware.py: the controller the record's usb names */
#endif
    config.webusbEnabled = true;
    config.webusbUrl = "https://example.com/ch32rv";
    config.deviceInterfaceGuid = "{0B1C2D3E-4F50-6172-8394-A5B6C7D8E9F0}";
    USBDevice.onBusEvent([](CH32RVUsbBusEvent e) {
        if (e == CH32RVUsbBusEvent::Configured) {
            configuredEvents++;
        } else if (e == CH32RVUsbBusEvent::Reset) {
            resetEvents++;
        }
    });
    USBDevice.onAnyControlRequest([](const CH32RVUsbDeviceControlRequestInfo &r) {
        observed++;
        if (r.stage == CH32RV_USB_DEVICE_CONTROL_STAGE_ACK) {
            acks++;
            /* DFU_DETACH (class, interface, host to device) answered: from here
             * the device is committed to leave. */
            if (detachAccept && r.bRequest == 0 && r.bmRequestType == 0x21) {
                detachAcked = true;
            }
        }
    });
    USBDevice.begin(config);
}

void loop()
{
    if (slowUs) {
        delayMicroseconds(slowUs);
    }
    deliverEvents();   /* the callbacks set in setup() run here */
    /* An accepted DFU_DETACH goes on even if the sketch ends the device as
     * soon as its status stage is out (within the 20 ms the stack waits
     * before leaving): end() resets into the bootloader and does not return. */
    if (detachAcked) {
        detachAcked = false;
        USBDevice.end();
        CONSOLE.println("DETACHEND RETURNED");
    }
    post();
    uint8_t buffer[64];
    /* read() only after peek() saw data: both run the USB task, and a packet
     * landing in read()'s would go uncounted either way. */
    const int ahead = directMode ? -1 : vendor.peek();
    const size_t n = ahead < 0 ? 0 : vendor.read(buffer, sizeof buffer);
    if (n && ahead >= 0) {
        if (buffer[0] == (uint8_t)ahead) {
            peeksMatched++;
        } else {
            peeksMissed++;
        }
    }
    if (n) {
        size_t sent = 0;
        while (sent < n && vendor.waitWritable(n - sent, 500)) {
            sent += vendor.write(buffer + sent, n - sent);
        }
        vendor.flush();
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
