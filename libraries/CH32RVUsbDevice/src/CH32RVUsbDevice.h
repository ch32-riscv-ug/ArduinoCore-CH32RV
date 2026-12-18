/* CH32RVUsbDevice - the chip's own USB as a device, on this library's own
 * device stack (CH32RVUsbDeviceCore.cpp, a controller driver per
 * CH32RVUsbDcd.h; ADR-0012, docs/guide/usb.ja.md).
 *
 * One device object, and the functions it offers declared against it:
 *
 *     #include <CH32RVUsbDevice.h>
 *
 *     CH32RVUsbDeviceHidKeyboard keyboard;            // SerialUSB is already there
 *
 *     void setup() {
 *         CH32RVUsbDeviceConfig config;
 *         config.product = "My gadget";
 *         USBDevice.begin(config);                   // or just SerialUSB.begin()
 *     }
 *
 * A function joins the device when it is declared (its constructor), in
 * declaration order, and the configuration descriptor is laid out from them
 * when begin() runs. A function the sketch never declares is not linked: the
 * classes come in only through these objects. USBDevice and SerialUSB are
 * predefined the way Serial is; a sketch that names neither links neither,
 * and may declare its own CH32RVUsbDevice instead (one device per sketch -
 * the stack runs one).
 *
 * The stack runs from ch32rv_usb_task(): after every loop(), inside delay(),
 * and in each SerialUSB call, and only does work when the controller raised an
 * event. A sketch that blocks elsewhere for long starves it; the host then sees
 * a stalled device, not a lost one.
 *
 * Runs on CH32X035/X033, the one series with a controller driver so far; on
 * the others begin() returns false with lastError() == Unsupported, so the
 * same sketch still builds there. Descriptors are laid out for full, high and
 * SuperSpeed alike, for the drivers to come. */
#pragma once

#include <Arduino.h>

#include <CH32RVCallback.h>
#include "CH32RVUsbDeviceTypes.h"

class CH32RVUsbDevice;

/* Which USB controller the device runs on (EspUsbController). Auto is the
 * series' usual one; the others name a controller on series that have more
 * than one (V30x: FS and HS, V20x: USBD and USBFS - not supported yet, see
 * docs/guide/usb.ja.md). */
enum class CH32RVUsbController : uint8_t {
    Auto = 0,
    FullSpeed,     /* USBFS / OTG_FS */
    HighSpeed,     /* USBHS */
    Usbd,          /* the device-only USBD of CH32V20x */
    SuperSpeed,    /* USBSS (CH32H417/H416) */
    HighSpeed2,    /* the second USBHS of CH32V407/V467 (USBHS2) */
};

/* How the Microsoft OS 2.0 descriptor set names the interfaces Windows should
 * bind WinUSB to (EspUsbDeviceMsOs20Layout). Windows resolves a function
 * subset only through usbccgp.sys, which it loads for a composite device, so a
 * single-interface device needs the flat form. */
enum CH32RVUsbDeviceMsOs20Layout : uint8_t {
    /* Subsets when the configuration has more than one interface, flat with
     * exactly one. */
    CH32RV_USB_DEVICE_MS_OS_20_AUTO = 0,
    CH32RV_USB_DEVICE_MS_OS_20_FLAT,
    CH32RV_USB_DEVICE_MS_OS_20_SUBSETS,
};

/* The default identity (CH32RV_USB_DEVICE_VID / _PID / _VERSION / _MANUFACTURER / _PRODUCT) is in
 * CH32RVUsbDeviceTypes.h, shared with CH32RVSoftUsbDevice. */
/* Interface names (iInterface) - what the host shows for each function. */
#define CH32RV_USB_CDC_NAME "CDC"
#define CH32RV_USB_HID_NAME "HID"
#define CH32RV_USB_MIDI_NAME "MIDI"
#define CH32RV_USB_VENDOR_NAME "Vendor"
#define CH32RV_USB_MSC_NAME "Mass storage"
#define CH32RV_USB_AUDIO_NAME "Audio"
#define CH32RV_USB_VIDEO_NAME "Camera"
#define CH32RV_USB_NET_NAME "Network"
#define CH32RV_USB_CCID_NAME "Smart card reader"
/* The DFU runtime's name: CH32RV_USB_DFU_RUNTIME_NAME (CH32RVUsbDeviceTypes.h). */
/* CH32RVUsbDeviceDfu's (DFU download): what `dfu-util -a` picks it by. */
#define CH32RV_USB_DFU_NAME "Firmware"
/* SCSI INQUIRY of CH32RVUsbDeviceMsc (8 / 16 / 4 characters) and the FAT RAM
 * disk's volume label (11). */
#define CH32RV_USB_MSC_VENDOR "CH32RV"
#define CH32RV_USB_MSC_PRODUCT "MSC"
#define CH32RV_USB_MSC_REVISION "1.0"
#define CH32RV_USB_MSC_VOLUME_LABEL "CH32RV"

struct CH32RVUsbDeviceConfig {
    /* The pid.codes test VID:PID: fine on a bench, not for a product. A
     * product needs its own (pid.codes, or the USB-IF). */
    uint16_t vid = CH32RV_USB_DEVICE_VID;
    uint16_t pid = CH32RV_USB_DEVICE_PID;
    /* bcdDevice, BCD: 0x0100 = 1.00. */
    uint16_t deviceVersion = CH32RV_USB_DEVICE_VERSION;
    const char *manufacturer = CH32RV_USB_DEVICE_MANUFACTURER;
    const char *product = CH32RV_USB_DEVICE_PRODUCT;
    /* nullptr: the chip's 64-bit unique ID in hex - unique per chip, by
     * contract: two boards on one host stay apart, and ch32rv's discovery
     * names the upload port after it (ch32rv-app://<serial>), so the port
     * keeps its name on another USB socket. The strings must outlive the
     * device. */
    const char *serialNumber = nullptr;
    /* The crystal on HSE, for controllers whose PHY needs it (V30x USBHS:
     * 3/4/5/8 MHz references divided from it). The Clock Source menu's
     * crystal when HSE is chosen there. */
#ifdef CH32RV_CLOCK_HSE_HZ
    uint32_t hseHz = CH32RV_CLOCK_HSE_HZ;
#else
    uint32_t hseHz = 8000000;
#endif
    uint16_t maxPowerMilliamps = 100;
    bool selfPowered = false;
    /* Declare remote wakeup in the configuration descriptor, so the host may
     * enable it; without it the host's SET_FEATURE is refused. */
    bool remoteWakeupSupported = false;
    /* A DFU runtime interface, so a host can send DFU_DETACH and re-upload
     * over USB alone (ch32rv isp --entry auto): added at begin() unless the
     * sketch declared its own CH32RVUsbDeviceDfuRuntime. About 0.5 KB of flash
     * and 20 bytes of RAM. false leaves the interface out; the code stays
     * linked, since this is a run-time choice - -DCH32RV_USB_NO_DEFAULT_DFU in
     * build_opt.h removes it from the build as well. */
    bool dfuRuntime = true;
    /* Names of the two interfaces a sketch has no object for: the default DFU
     * runtime (CH32RV_USB_DFU_RUNTIME_NAME - see there before changing it)
     * and the HID interface all HID classes share. nullptr keeps the default. */
    const char *dfuRuntimeName = nullptr;
    const char *hidInterfaceName = nullptr;
    /* WebUSB: a browser may reach the device, and shows webusbUrl (the
     * landing page) when it is plugged in. Needs a BOS, so a vendor interface
     * or the DFU runtime has to be there. */
    bool webusbEnabled = false;
    const char *webusbUrl = nullptr;
    /* Microsoft OS 2.0 descriptors: what makes Windows bind WinUSB to the
     * vendor and DFU runtime interfaces without a driver install. */
    CH32RVUsbDeviceMsOs20Layout msOs20Layout = CH32RV_USB_DEVICE_MS_OS_20_AUTO;
    /* The DeviceInterfaceGUIDs Windows records for the vendor interface: what
     * a host application looks the device up by. "{8-4-4-4-12}", braces
     * included; anything else fails begin() with InvalidArgument. nullptr
     * keeps EspUsbDevice's default - give a product its own. */
    const char *deviceInterfaceGuid = nullptr;
    /* Ask Windows to treat the device as composite whatever its interface
     * count (MS_OS_20_FEATURE_CCGP_DEVICE); forces the subset layout. */
    bool msOs20CcgpDevice = false;
    /* wVendorRevision. Windows re-reads the properties only when it changes;
     * 0 derives it from the set's own bytes, so it moves with them. */
    uint16_t msOs20VendorRevision = 0;
    CH32RVUsbController controller = CH32RVUsbController::Auto;
};

/* One control request, as onAnyControlRequest() reports it
 * (EspUsbDeviceControlRequestInfo). stage: CH32RV_USB_DEVICE_CONTROL_STAGE_*. */
struct CH32RVUsbDeviceControlRequestInfo {
    uint8_t rhport = 0;
    uint8_t stage = 0;
    uint8_t bmRequestType = 0;
    uint8_t bRequest = 0;
    uint16_t wValue = 0;
    uint16_t wIndex = 0;
    uint16_t wLength = 0;
    /* At ACK: the bytes of the data stage the device answered (IN), 0 when
     * none. */
    uint16_t responseLength = 0;
    /* At SETUP: someone answered it (false: it was stalled). At ACK: true. */
    bool handled = false;
};

/* add*Listener()'s ids (CH32RVUsbHostListenerId's twin): 0 is none. */
typedef uint32_t CH32RVUsbDeviceListenerId;
static constexpr CH32RVUsbDeviceListenerId CH32RV_USB_DEVICE_INVALID_LISTENER_ID = 0;

/* What happened on the bus, as onBusEvent() reports it. */
enum class CH32RVUsbBusEvent : uint8_t {
    Reset,          /* a bus reset: the configuration is gone */
    Configured,     /* SET_CONFIGURATION 1: ready() is now true */
    Unconfigured,   /* SET_CONFIGURATION 0 */
    Suspended,
    Resumed,
};

enum class CH32RVUsbDeviceError : uint8_t {
    None = 0,
    Unsupported,          /* no USB device support on this series (yet) */
    PortUnavailable,      /* config.controller names one this part lacks */
    NotStarted,           /* sendHidReport() before begin() */
    NotReady,             /* the host has not configured the device, or the endpoint stayed busy */
    AlreadyStarted,       /* begin() again, or a function added after begin() */
    TooManyInstances,     /* more of one class than the device takes */
    OutOfEndpoints,       /* the functions need more endpoints than exist */
    DescriptorTooLarge,   /* over CH32RV_USB_CONFIG_MAX (512) bytes */
    InvalidArgument,      /* a config field is malformed (deviceInterfaceGuid) */
    Busy,                 /* the controller is a USB host right now (CH32RVUsbHost) */
    ReportIdConflict,     /* two HID classes on one interface under the same report ID */
};

/* Where descriptors go. Nothing is laid out in RAM: a descriptor set is
 * produced again whenever it is needed, and the writer keeps what the moment
 * wants -
 *   counting       how long it is (no buffer);
 *   a window       the bytes [skip, skip + room) into `out`: GET_DESCRIPTOR
 *                  is answered one EP0 packet at a time this way;
 *   visiting       each descriptor's first bytes handed to `visit` (the stack
 *                  finds the endpoints of an alternate setting so).
 * With `companions` set (SuperSpeed) a 6-byte endpoint companion follows every
 * endpoint descriptor (USB 3.2 9.6.7): bulk bursts CH32RV_USB_SS_BULK_BURST
 * packets, no streams; a periodic endpoint moves one packet per interval
 * unless superSpeedBurst() said more for it. Whole descriptors only, in order. */
struct CH32RVUsbDescriptorWriter {
    uint8_t *out = nullptr;
    uint32_t skip = 0;
    uint32_t room = 0;
    uint32_t length = 0;          /* bytes produced so far */
    bool companions = false;
    void (*visit)(void *context, const uint8_t *head, uint8_t headLength) = nullptr;
    void *context = nullptr;
    bool done = false;            /* a visitor that has what it wanted: the rest is skipped */
    uint16_t *crc = nullptr;      /* CRC-16/CCITT of every byte, when set */

    void put(const uint8_t *data, uint16_t n);
    void u8(uint8_t v);
    void u16(uint16_t v);
    void u24(uint32_t v);
    void u32(uint32_t v);
    void bytes(const uint8_t *data, uint16_t n) { put(data, n); }
    /* SuperSpeed: the companion of the next endpoint descriptor written, a
     * periodic one. bMaxBurst `maxBurst` (packets per burst - 1, 0-15) and,
     * for an isochronous endpoint, Mult `mult` (bursts per service interval
     * - 1, 0-2): up to (maxBurst + 1) x (mult + 1) packets per interval,
     * which wBytesPerInterval says in bytes (`bytesPerInterval`, 0 for all
     * of them, and never more). One transfer is then one interval.
     * maxBurst is cut to its 4 bits and mult to 2, the most USB 3.2 has; a
     * mult on an interrupt endpoint is dropped. Bulk endpoints keep
     * CH32RV_USB_SS_BULK_BURST, the window the USBSS driver offers. Below
     * SuperSpeed there is no companion and the call does nothing, so a class
     * makes it at every speed. */
    void superSpeedBurst(uint8_t maxBurst, uint8_t mult = 0, uint16_t bytesPerInterval = 0)
    {
        _burst = (uint8_t)(0x80u | (maxBurst & 0x0Fu));
        _mult = (uint8_t)(mult > 2 ? 2 : mult);
        _bytesPerInterval = bytesPerInterval;
    }

private:
    void emit(uint8_t v);
    uint8_t _left = 0;            /* bytes of the current descriptor still to come */
    uint8_t _have = 0;
    uint8_t _head[8] = {};
    uint8_t _burst = 0;           /* bit 7: superSpeedBurst() set it for the next endpoint */
    uint8_t _mult = 0;
    uint16_t _bytesPerInterval = 0;
};

/* What one class contributes. Each class file has one, as a constant; the
 * device reads it at begin(). */
struct CH32RVUsbFunctionType {
    /* Write this function's descriptors for interface `itf` onward to `w`,
     * taking endpoint numbers from *ep (and advancing it); `str` is its
     * string index; `speed` the form (bulk 64 / 512 / 1024, intervals in
     * frames or microframes). Called whenever the descriptor is needed, so
     * the same every time. False when the function cannot be described. */
    bool (*descriptor)(const class CH32RVUsbDeviceFunction &self, CH32RVUsbDescriptorWriter &w, uint8_t itf,
                       uint8_t *ep, uint8_t str, CH32RVUsbSpeed speed);
    uint8_t interfaces;
    uint8_t maxInstances;         /* how many of the class one device takes */
    /* The config field that names this interface, when the sketch has no
     * object to call setName() on (the HID interface, the default DFU). */
    const char *CH32RVUsbDeviceConfig::*configName;
    /* Windows should bind WinUSB to this interface (MS OS 2.0): 1 with the
     * compatible ID alone, 2 with DeviceInterfaceGUIDs as well (the
     * device's), 3 with the DFU runtime's (CH32RV_USB_DFU_RUNTIME_GUID). */
    uint8_t winusb;
};

/* Base of every class object. Declaring one attaches it to the device. */
class CH32RVUsbDeviceFunction {
public:
    /* The interface name the host shows (string descriptor). Set before
     * begin(); the string must outlive the device. */
    void setName(const char *name) { _name = name; }
    const char *name() const { return _name; }
    /* What the host is shown: name(), or the config field that overrides it
     * (CH32RVUsbDeviceConfig::hidInterfaceName / dfuRuntimeName). */
    const char *interfaceName() const;
    /* Which of its class this is (0 for the first CDC port, 1 for the
     * second ...), in declaration order. */
    uint8_t instance() const { return _instance; }
    /* Its first interface number, once the device has begun. */
    uint8_t interfaceNumber() const { return _interface; }
    uint8_t winusb() const { return _type.winusb; }
    /* False when the device refused it (see CH32RVUsbDevice::lastError()). */
    bool attached() const { return _attached; }
    CH32RVUsbDevice &device() const { return _device; }
    /* For a class's descriptor writer: its settings cannot be laid out, so
     * begin() fails with lastError() == InvalidArgument. Returns false. */
    bool refuseSettings() const;

protected:
    CH32RVUsbDeviceFunction(CH32RVUsbDevice &device, const CH32RVUsbFunctionType &type,
                            const char *name);
    /* Leave the device's functions, or join them again at the end, before
     * the device begins: a function left with nothing to describe (the
     * shared HID interface once its classes all have interfaces of their
     * own). False once the device has begun. */
    bool leaveDevice();
    bool joinDevice();

    /* The device stack (CH32RVUsbDeviceCore.cpp) calls these in normal context
     * - from loop() / delay() through ch32rv_usb_task(), never from the
     * interrupt. */
    /* A bus reset, end(), or the host unconfigured the device: forget the
     * transfers in flight (their buffers are free again). */
    virtual void usbReset() {}
    /* The host chose the configuration; this function's endpoints (alternate
     * setting 0) are open. */
    virtual void usbConfigured(CH32RVUsbSpeed speed) { (void)speed; }
    /* A class or vendor request for one of its interfaces or endpoints, or a
     * standard GET_DESCRIPTOR to one of its interfaces. In the Setup stage
     * answer with device().controlIn / controlOut / controlStatus and return
     * true, or return false to stall. Data: the controlOut() buffer is full.
     * Ack: the status stage went out. */
    virtual bool usbControl(CH32RVUsbControlStage stage, const CH32RVUsbSetup &setup)
    {
        (void)stage;
        (void)setup;
        return false;
    }
    /* SET_INTERFACE on one of its interfaces; the stack has already opened
     * the endpoints of `alternate`. False stalls the request. */
    virtual bool usbSetInterface(uint8_t interfaceNumber, uint8_t alternate)
    {
        (void)interfaceNumber;
        return alternate == 0;
    }
    /* A transfer on one of its endpoints (address, bit 7 for IN) finished;
     * `length` is what moved (an OUT transfer ends early on a short packet). */
    virtual void usbTransferred(uint8_t address, uint32_t length)
    {
        (void)address;
        (void)length;
    }
    /* The host cleared a halt on one of its endpoints (data toggle back to DATA0). */
    virtual void usbHaltCleared(uint8_t address) { (void)address; }
    /* Each time the stack runs while the device is configured and awake:
     * timed work (HID's idle reports). */
    virtual void usbPoll() {}
    /* For deliverEvents() (ch32rv_deliver.h), outside the stack: the function
     * that runs the sketch's notification callbacks for what the hooks above
     * recorded, returning how many ran. A class names it when the sketch
     * registers such a callback - a pointer rather than a virtual function,
     * so a class whose callbacks are never set links none of that code. */
    typedef size_t (*Deliver)(CH32RVUsbDeviceFunction &function);
    void deliverWith(Deliver deliver) { _deliver = deliver; }

private:
    friend class CH32RVUsbDevice;
    friend struct CH32RVUsbDeviceCore;
    CH32RVUsbDevice &_device;
    const CH32RVUsbFunctionType &_type;
    const char *_name;
    CH32RVUsbDeviceFunction *_next = nullptr;   /* the device's next function */
    uint8_t _instance = 0;
    uint8_t _interface = 0;
    bool _attached = false;
    Deliver _deliver = nullptr;
};

class CH32RVUsbDevice {
    friend struct CH32RVUsbDeviceCore;
    friend class CH32RVUsbDeviceFunction;

public:
    constexpr CH32RVUsbDevice() {}

    /* Lay out the descriptors from the declared functions and connect.
     * False, with lastError() set, when that is impossible. While started,
     * another call is refused (AlreadyStarted): to change the configuration,
     * end() first. */
    bool begin();
    bool begin(const CH32RVUsbDeviceConfig &config);
    /* Leave the bus. begin() may be called again afterwards. A departure
     * the host has already been answered for - an accepted DFU_DETACH, a
     * 1200 bps touch - is not taken back: end() then resets into the
     * bootloader (or, on H41x, comes back in DFU mode) and does not return. */
    void end();

    bool started() const { return _started; }
    /* The host has configured the device (and keeps it configured while the
     * bus is suspended). started() is begin() having succeeded. */
    bool ready() const;
    /* Run the USB stack once. The core already does after every loop() and
     * inside delay(); a sketch busy elsewhere for long can call it. */
    void task();
    /* The bus is suspended (the host is asleep or the cable is unplugged
     * while VBUS stays). */
    bool suspended() const;
    /* The host has enabled remote wakeup (SET_FEATURE); only when the
     * configuration declares it (CH32RVUsbDeviceConfig::remoteWakeupSupported). */
    bool remoteWakeupEnabled() const;
    /* Wake a suspended host, if it enabled remote wakeup. */
    bool remoteWakeup();

    CH32RVUsbDeviceError lastError() const { return _error; }
    const char *lastErrorName() const;

    /* Leave the bus and reset into the factory USB bootloader (1a86:55e0
     * on X035/X033), where ch32rv's `isp` writes the chip. Does not return.
     * On a series without one, a plain reset. */
    [[noreturn]] static void enterBootloader();
    /* The same, once the transfer being answered has gone out - for code
     * running inside a USB callback (a DFU_DETACH, a 1200 bps touch). */
    static void requestBootloader();

    /* CDC ports one device takes. */
    static uint8_t maxCdcPorts();

    /* How many functions are attached, and the one at `i`. */
    uint8_t functionCount() const { return _count; }
    CH32RVUsbDeviceFunction *function(uint8_t i) const;

    /* Send an input report on HID interface `instance` (0: the first; see
     * CH32RVUsbDeviceHidClass::enableOwnInterface()), waiting up to
     * timeoutMs for the endpoint. EspUsbDevice's low-level path; the HID
     * classes use it. */
    bool sendHidReport(uint8_t instance, uint8_t reportId, const void *data, size_t length,
                       uint32_t timeoutMs = 100);

    /* The wVendorRevision of the Microsoft OS 2.0 set in use (the set itself:
     * microsoftOs20Descriptor() below). */
    uint16_t microsoftOs20VendorRevision() const;
    bool microsoftOs20UsesSubsets() const;
    /* Interfaces in the configuration (after begin()). */
    uint8_t interfaceCount() const;

    /* Answer a GET request with bytes produced as each EP0 packet goes out:
     * fill(context, offset, buffer, n) writes bytes [offset, offset + n) of a
     * `length`-byte answer. For descriptors that are not kept in RAM. */
    bool controlInGenerated(uint16_t length, void (*fill)(void *context, uint32_t offset, uint8_t *buffer, uint16_t n),
                            void *context);

    /* For the classes: transfers on their endpoints (address, bit 7 for IN).
     * The buffer stays theirs until usbTransferred(). False while a transfer
     * is in flight there, when the device is not configured, or for one
     * longer than maxTransfer(). */
    bool transfer(uint8_t address, void *buffer, uint32_t length);
    /* The longest transfer() the controller takes at once: 65535 bytes, or
     * (USBSS) one whose packets follow each other without the device task
     * in between - a borrowed stream at SuperSpeed goes as one. */
    size_t maxTransfer() const;
    bool transferBusy(uint8_t address) const;
    /* Drop the transfer in flight there: no usbTransferred() for it. */
    void abort(uint8_t address);
    void stall(uint8_t address);
    bool stalled(uint8_t address) const;
    /* Answers to a request in usbControl()'s Setup stage. controlIn sends at
     * most wLength bytes; the data must stay valid until the Ack stage. */
    bool controlIn(const void *data, uint16_t length);
    bool controlOut(void *buffer, uint16_t length);
    bool controlStatus();
    /* The current request's data-stage bytes so far: 0 at SETUP, the actual
     * total at DATA and ACK (either direction, no ZLP or status packet). */
    uint16_t controlActualBytes() const;
    /* The speed the host chose. */
    CH32RVUsbSpeed speed() const;
    bool highSpeed() const { return speed() != CH32RVUsbSpeed::Full; }

    /* EspUsbDevice's way to add a class. A class object attaches itself when
     * it is made, so this only says whether it is in: true when it is, false
     * once begun (AlreadyStarted) or past its class's instances. */
    bool addClass(CH32RVUsbDeviceFunction *f) { return f && attach(*f); }
    const CH32RVUsbDeviceConfig &config() const { return _config; }
    /* The largest packet the controller's endpoints hold (once begun; before,
     * the series' largest). */
    uint16_t maxPacketSize() const { return _maxPacket; }

    /* --- what the host is shown (EspUsbDevice's names) ---
     * Built when asked, the way the host would get them now, into one shared
     * heap buffer: a pointer stays valid until the next call of any of these
     * that builds (configuration, other-speed, BOS, MS OS 2.0, HID report).
     * nullptr before begin(), when there is no such descriptor, or when the
     * heap is out. Nothing of this is kept or linked unless a sketch calls
     * it. */
    const uint8_t *deviceDescriptor();
    /* index 0 (the one configuration), at the speed in use - full speed
     * before a host chose. Its length is bytes 2-3. */
    const uint8_t *configurationDescriptor(uint8_t index = 0);
    const uint8_t *configurationDescriptorForSpeed(uint8_t index, bool highSpeed);
    const uint8_t *configurationDescriptorFor(CH32RVUsbSpeed speed);
    /* High-speed capable devices only (nullptr otherwise). */
    const uint8_t *deviceQualifierDescriptor();
    const uint8_t *otherSpeedConfigurationDescriptor(uint8_t index, bool currentHighSpeed);
    const uint8_t *bosDescriptor();
    uint16_t bosDescriptorLength();
    const uint8_t *microsoftOs20Descriptor();
    uint16_t microsoftOs20DescriptorLength();
    /* UTF-16LE, element 0 is (3 << 8) | length in bytes, as TinyUSB's. langid
     * is not looked at: there is one language (0x0409). Valid until the next
     * stringDescriptor() call. */
    const uint16_t *stringDescriptor(uint8_t index, uint16_t langid = 0x0409);
    /* HID interface `instance`'s report descriptor (merged when several
     * classes share it): the interfaces in the device's order, 0 the first. */
    const uint8_t *hidReportDescriptor(uint8_t instance = 0);
    uint16_t hidReportDescriptorLength(uint8_t instance = 0);

    typedef CH32RVCallback<void(const CH32RVUsbDeviceControlRequestInfo &)> ControlRequestObserver;
    /* Watch control requests, including those the library answers itself
     * (EspUsbDevice::onAnyControlRequest): at SETUP for every vendor request
     * (handled false when it was stalled), at ACK for every control transfer
     * that completes. Delivered from deliverEvents(), in order; eight are
     * kept until then, more are dropped (droppedControlRequests()). */
    void onAnyControlRequest(ControlRequestObserver observer);

    typedef CH32RVCallback<void(CH32RVUsbBusEvent)> BusEventCallback;
    /* Reset, configured / unconfigured, suspended / resumed, in the order they
     * happened, from deliverEvents(). Eight are kept until then; more are
     * dropped (droppedBusEvents()). */
    void onBusEvent(BusEventCallback callback);

    /* More receivers of one event beside its on*() (the same as CH32RVUsbHost's add*Listener()): each listener
     * gets every event, after the on*() callback, in the order added; at most CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT
     * (4) of an event kind across the objects that have it (0 when full or the callback is empty). The classes
     * have their own (CH32RVUsbDeviceCdcSerial::addLineStateListener() and so on); every id comes back out through
     * removeListener() here. A sketch that never adds one links none of it; on*() keeps working beside them.
     * Listeners run where on*() does (deliverEvents()); what they get is valid only during the call. */
    CH32RVUsbDeviceListenerId addBusEventListener(BusEventCallback callback);
    CH32RVUsbDeviceListenerId addControlRequestListener(ControlRequestObserver observer);
    bool removeListener(CH32RVUsbDeviceListenerId listenerId);
    /* Notifications that did not fit before a deliverEvents(), since begin(). */
    uint32_t droppedBusEvents() const;
    uint32_t droppedControlRequests() const;

private:
    friend struct CH32RVUsbDeviceListeners;
    friend class CH32RVUsbDeviceDfuRuntime;   /* restartWithOnly() */
    friend struct CH32RVUsbDeviceHidDescriptor;   /* ReportIdConflict */
    /* Leave the bus and come back with `only` as the device's one function -
     * the DFU mode of CH32RVUsbDeviceDfuRuntime, which ends in a reset. The
     * other functions are dropped for good. False if the device cannot begin
     * again. */
    bool restartWithOnly(CH32RVUsbDeviceFunction &only);

    /* The configuration descriptor for one speed (CONFIGURATION or
     * OTHER_SPEED_CONFIGURATION) to `w`; its length, 0 when it cannot be laid
     * out (lastError()). For the USB stack. */
    uint16_t buildConfiguration(CH32RVUsbDescriptorWriter &w, CH32RVUsbSpeed speed, uint8_t descriptorType);
    /* The class objects attach themselves (CH32RVUsbDeviceFunction's constructor). */
    bool attach(CH32RVUsbDeviceFunction &f);
    /* Take a function out again, before begin() (CH32RVUsbDeviceFunction::leaveDevice()). */
    bool detach(CH32RVUsbDeviceFunction &f);
    CH32RVUsbDeviceFunction *_first = nullptr;   /* the functions, in declaration order */
    CH32RVUsbDeviceConfig _config;
    uint8_t _count = 0;
    uint8_t _endpoints = 8;       /* the controller's endpoint numbers 0.._endpoints-1 */
    uint16_t _maxPacket = CH32RV_USB_MAX_PACKET;   /* the largest packet its endpoints hold */
    bool _started = false;
    CH32RVUsbDeviceError _error = CH32RVUsbDeviceError::None;
};

/* The predefined device, as Serial is predefined (CH32RVUsbDeviceInstance.cpp). */
extern CH32RVUsbDevice USBDevice;

#include "CH32RVUsbDeviceBulkStream.h"
#include "CH32RVUsbDeviceCdcSerial.h"
#include "CH32RVUsbDeviceDfuRuntime.h"
#include "CH32RVUsbDeviceDfu.h"
#include "CH32RVUsbDeviceHid.h"
#include "CH32RVUsbDeviceMidi.h"
#include "CH32RVUsbDeviceVendor.h"
#include "CH32RVUsbDeviceMsc.h"
#include "CH32RVUsbDeviceCcid.h"
#include "CH32RVUsbDeviceNet.h"
#include "CH32RVUsbDeviceVideo.h"
#include "CH32RVUsbDeviceAudio.h"
