/* CH32RVSoftUsbDevice: a low-speed USB device done in software, on CH32V003 and the CH32V00x family (V002 / V004 /
 * V005 / V006 / V007, M007) at 48 MHz, with D+ and D- on two pins 0..7 of one port and D- pulled up by 1.5 kohm
 * (to 3.3 V, or from a third pin). Experimental.
 *
 * The device answers the standard requests and holds the descriptors; its functions are interfaces added to it
 * (CH32RVSoftUsbDeviceFunction), declared as CH32RVUsbDevice's are: the HID serial (SerialSoftUSB.h) so far.
 * The predefined SoftUsbDevice is the one they join and SerialSoftUSB.begin() starts.
 *
 *     #include <SerialSoftUSB.h>
 *     void setup() { SerialSoftUSB.begin(); }      // starts SoftUsbDevice
 *
 * Costs (SerialSoftUSB's README has the numbers): the USB interrupt runs from RAM at the top priority, and SysTick,
 * the USARTs and the software interrupt that answers the requests are set one level below it (ch32rv_priority.h) -
 * a handler that runs long at the top level breaks the USB. One device per sketch. */
#pragma once

#include <Arduino.h>
#include <CH32RVUsbDeviceTypes.h>

#if (defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V004) ||        \
     defined(CH32RV_SERIES_CH32V005) || defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) ||        \
     defined(CH32RV_SERIES_CH32M007)) && F_CPU == 48000000L
#define CH32RV_SOFTUSB_SUPPORTED 1
#endif

/* The pins begin() takes when neither setPins() nor the board (PIN_USB_DP / PIN_USB_DM / PIN_USB_DPU) names them:
 * rv003usb's wiring - D+ PD3, D- PD4, D-'s 1.5 kohm pull-up from PD5 -, the one its bootloaders
 * (bootloaders/rv003usb) take. -1 for the pull-up: wired to 3.3 V. Change them in build_opt.h. */
#ifndef CH32RV_SOFTUSB_DEFAULT_DP
#define CH32RV_SOFTUSB_DEFAULT_DP PD3
#define CH32RV_SOFTUSB_DEFAULT_DM PD4
#define CH32RV_SOFTUSB_DEFAULT_DPU PD5
#endif

class CH32RVSoftUsbDevice;
class CH32RVSoftUsbDeviceFunction;

/* The device's identity, as CH32RVUsbDeviceConfig's fields (the same defaults: pid.codes' test pair - not for
 * products, name your own -, the manufacturer "ch32-riscv-ug", the part number as the product). The strings are
 * ASCII and must outlive the device (begin() keeps the pointers). */
struct CH32RVSoftUsbDeviceConfig {
    uint16_t vid = CH32RV_USB_DEVICE_VID;
    uint16_t pid = CH32RV_USB_DEVICE_PID;
    uint16_t deviceVersion = CH32RV_USB_DEVICE_VERSION;
    const char *manufacturer = CH32RV_USB_DEVICE_MANUFACTURER;
    const char *product = CH32RV_USB_DEVICE_PRODUCT;
    const char *serialNumber = nullptr;   /* none by default */
    uint16_t maxPowerMilliamps = 100;
    /* A DFU runtime interface (no endpoint), added last at begin(), as CH32RVUsbDeviceConfig's: a host's
     * DFU_DETACH restarts the board into its USB bootloader, whatever the sketch's functions are. Its interface is
     * named CH32RV_USB_DFU_RUNTIME_NAME, and Microsoft OS 2.0 descriptors bind WinUSB to it on Windows. */
    bool dfuRuntime = true;
};

/* One packet as the bus sends it (its bytes from the SYNC with the CRC, 3 a word): an interrupt IN's buffer. */
struct CH32RVSoftUsbPacket {
    uint32_t w[5];
};

/* What a kind of function is, in flash (one table for the class, as CH32RVUsbDevice's CH32RVUsbFunctionType). The
 * device calls the hooks from the software interrupt (below the USB one), in the order the host's requests come. */
struct CH32RVSoftUsbFunctionType {
    /* Its descriptors in the configuration: the interface descriptor first (its bInterfaceNumber, byte 2, is put in
     * by the device), then the class's and the endpoints'. */
    const uint8_t *descriptor;
    uint8_t descriptorLength;
    /* Where in it its interrupt IN endpoint's bEndpointAddress is (the device puts in 0x80 | endpoint()), 0: none. */
    uint8_t endpointOffset;
    /* The HID report descriptor (GET_DESCRIPTOR 0x22 to this interface), or nullptr. With one, the HID descriptor
     * follows the interface descriptor (bytes 9 to 17) and the device puts its length in wDescriptorLength (16, 17). */
    const uint8_t *reportDescriptor;
    uint16_t reportDescriptorLength;
    /* A request to this interface (the recipient interface, wIndex its number) other than GET_DESCRIPTOR: answer it
     * through the device (reply(), replyStream(), statusIn()) and return true, or return false to STALL it. */
    bool (*setup)(CH32RVSoftUsbDeviceFunction &self, const uint8_t *request);
    /* One OUT packet of the data stage of a request setup() took: its words as the bus took them (the PID first,
     * the stuffed bits dropped) and its length in bits; its CRC not checked yet. nullptr: none taken. */
    void (*outData)(CH32RVSoftUsbDeviceFunction &self, const uint32_t *raw, int bits);
    /* One chunk of a reply started with replyStream(): the DATA packet's words (ch32rv_softusb::pack / pack_words)
     * for bytes off .. off + n of the reply. */
    void (*packReply)(CH32RVSoftUsbDeviceFunction &self, uint32_t *words, uint8_t pid, uint16_t off, uint8_t n);
    /* The device begins (before it attaches): the function's own state as new. nullptr: none. */
    void (*reset)(CH32RVSoftUsbDeviceFunction &self);
};

/* Base of every function object: one interface. Declaring one adds it to SoftUsbDevice (before its begin()), as
 * CH32RVUsbDevice's functions; the interfaces are numbered in that order. One device: the bus has one state. */
class CH32RVSoftUsbDeviceFunction {
public:
    CH32RVSoftUsbDeviceFunction(const CH32RVSoftUsbDeviceFunction &) = delete;
    CH32RVSoftUsbDeviceFunction &operator=(const CH32RVSoftUsbDeviceFunction &) = delete;
    /* Its interface number: the order it was declared in. */
    uint8_t interfaceNumber() const { return _number; }
    /* Its interrupt IN endpoint: interfaceNumber() + 1 (a low-speed device has two besides EP0, so two functions
     * with one). */
    uint8_t endpoint() const { return (uint8_t)(_number + 1u); }
    static CH32RVSoftUsbDevice &device();

protected:
    explicit CH32RVSoftUsbDeviceFunction(const CH32RVSoftUsbFunctionType &type);

private:
    friend class CH32RVSoftUsbDevice;
    friend struct CH32RVSoftUsbCore;
    const CH32RVSoftUsbFunctionType &_type;
    CH32RVSoftUsbDeviceFunction *_next = nullptr;
    uint8_t _number = 0;
};

class CH32RVSoftUsbDevice {
public:
    constexpr CH32RVSoftUsbDevice() {}
    /* D+ and D- (two pins 0..7 of one port) and, where D-'s 1.5 kohm pull-up hangs on a pin, that pin (driven high
     * to attach). Before begin(); without it begin() takes the board's (PIN_USB_DP / PIN_USB_DM / PIN_USB_DPU), else
     * CH32RV_SOFTUSB_DEFAULT_DP / DM / DPU. false: not two such pins. */
    bool setPins(int dp, int dm, int dpu = -1);
    /* Attach with the functions declared on it. false where the software USB cannot run (not CH32V003 / V00x /
     * M007 at 48 MHz, or no pins), with no function, or with a third function that has an interrupt endpoint. */
    bool begin(const CH32RVSoftUsbDeviceConfig &config);
    /* The same with the default config but its USB ids. */
    bool begin(uint16_t vid = CH32RV_USB_DEVICE_VID, uint16_t pid = CH32RV_USB_DEVICE_PID);
    const CH32RVSoftUsbDeviceConfig &config() const { return _config; }
    void end();
    bool started() const { return _started; }
    /* The host has set a configuration (SET_CONFIGURATION 1). */
    bool configured() const;

    /* For an interface's setup(): the reply to its request. reply(): bytes in flash or RAM (kept until sent);
     * replyStream(): `len` bytes made chunk by chunk by its packReply(); statusIn(): no data, the status stage. */
    void reply(const uint8_t *data, uint16_t len, uint16_t wLength);
    void replyStream(CH32RVSoftUsbDeviceFunction &from, uint16_t len, uint16_t wLength);
    void statusIn();
    /* Restart into the bootloader once the request being answered is done (its status stage acknowledged, or the
     * next request seen): the convention the UIAPduino's bootloaders keep (bootloaders/uiapduino). */
    void rebootToBootloaderAfterThisRequest();

    /* An interrupt IN endpoint (1 or 2; a low-speed device has two besides EP0): its next DATA packet, len (0 to 8)
     * bytes made in `packet`, which the caller keeps until the host has taken it (interruptInBusy() false). The data
     * toggle is the device's (DATA0 again after SET_CONFIGURATION, CLEAR_FEATURE(HALT) and a bus reset). false: the
     * last one not taken yet, not configured, or ep / len out of range. */
    bool sendInterruptIn(uint8_t ep, CH32RVSoftUsbPacket &packet, const uint8_t *data, uint8_t len);
    bool interruptInBusy(uint8_t ep) const;

private:
    friend class CH32RVSoftUsbDeviceFunction;
    friend struct CH32RVSoftUsbCore;
    CH32RVSoftUsbDeviceFunction *_first = nullptr;
    CH32RVSoftUsbDeviceConfig _config;
    int16_t _dp = -1, _dm = -1, _dpu = -1;   /* pins (pads above 127: int16_t) */
    bool _started = false;
};

extern CH32RVSoftUsbDevice SoftUsbDevice;

inline CH32RVSoftUsbDevice &CH32RVSoftUsbDeviceFunction::device() { return SoftUsbDevice; }
