/* USB smart card reader (CCID, EspUsbDeviceCcid): one emulated slot whose
 * "card" the sketch answers - the host's PC/SC stack sees a reader, and
 * every APDU it sends arrives in onApdu(). Included by CH32RVUsbDevice.h. */
#pragma once

/* Low two bits of bStatus (the wire encoding). */
enum CH32RVUsbDeviceCcidIccStatus : uint8_t {
    CH32RV_USB_DEVICE_CCID_ICC_ACTIVE = 0,   /* card present and activated */
    CH32RV_USB_DEVICE_CCID_ICC_INACTIVE = 1, /* card present, not activated */
    CH32RV_USB_DEVICE_CCID_ICC_ABSENT = 2,   /* no card in the slot */
};

/* bError values this reader reports (CCID 1.1 table 6.2-2). */
enum CH32RVUsbDeviceCcidError : uint8_t {
    CH32RV_USB_DEVICE_CCID_ERROR_CMD_NOT_SUPPORTED = 0x00,
    CH32RV_USB_DEVICE_CCID_ERROR_BAD_SLOT = 0x05,
    CH32RV_USB_DEVICE_CCID_ERROR_HW_ERROR = 0xFB,
    CH32RV_USB_DEVICE_CCID_ERROR_XFR_OVERRUN = 0xFC,
    CH32RV_USB_DEVICE_CCID_ERROR_ICC_MUTE = 0xFE,
    CH32RV_USB_DEVICE_CCID_ERROR_CMD_ABORTED = 0xFF,
};

/* Longest ATR ISO 7816-3 allows. */
static constexpr size_t CH32RV_USB_DEVICE_CCID_MAX_ATR = 33;

/* A message by default: a 10-byte header and a short APDU exchange (261).
 * The class's own two buffers hold this or one packet of the fastest
 * controller the part has, whichever is larger. */
static constexpr uint16_t CH32RV_USB_DEVICE_CCID_DEFAULT_MESSAGE = 10 + 261;
static constexpr uint16_t CH32RV_USB_DEVICE_CCID_BUFFER =
    CH32RV_USB_MAX_PACKET > CH32RV_USB_DEVICE_CCID_DEFAULT_MESSAGE ? CH32RV_USB_MAX_PACKET
                                                                   : CH32RV_USB_DEVICE_CCID_DEFAULT_MESSAGE;

/* EspUsbCcidConfig's names. messageBytes is one whole message, its 10-byte
 * header included. 0 (automatic) is decided at begin(): 271 bytes (a short
 * APDU and its answer), or the controller's bulk OUT packet when that is
 * larger - 512 on USBHS, 1024 on USBSS - since a short-APDU reader's
 * dwMaxCCIDMessageLength is at least wMaxPacketSize (CCID 1.1 section 5.1).
 * Another value, 64 to 65535, is kept as it is: begin() fails
 * (InvalidArgument) when it is under that packet, rather than raise it. Over
 * CH32RV_USB_DEVICE_CCID_BUFFER it needs the sketch's two buffers of
 * messageBytes each (nothing is allocated). removable false leaves the slot
 * change notifications - and their interrupt endpoint - out: insert the card
 * before begin() and keep it. The same rules as EspUsbDevice v3. */
struct CH32RVUsbCcidConfig {
    size_t messageBytes = 0;
    uint8_t *messageBuffer = nullptr;
    uint8_t *responseBuffer = nullptr;
    bool removable = true;
};

class CH32RVUsbDeviceCcid : public CH32RVUsbDeviceFunction {
public:
    /* Answer one exchange: write the response (including SW1 SW2) into
     * `response`, at most `capacity` bytes, and return its length; 0 fails the
     * command (ICC_MUTE). Runs inside the USB stack: no blocking. */
    typedef CH32RVCallback<size_t(const uint8_t *apdu, size_t length, uint8_t *response, size_t capacity)> ApduCallback;
    typedef ApduCallback EscapeCallback;
    /* The host activated (true) or deactivated (false) the card: from
     * deliverEvents(), with the state then (several changes before it arrive
     * as one call). onApdu() and onEscape() are providers:
     * called inside the USB service while the host waits for the answer. */
    typedef CH32RVCallback<void(bool on)> PowerCallback;

    explicit CH32RVUsbDeviceCcid(CH32RVUsbDevice &device = USBDevice);

    /* While the device is stopped; false (nothing changed) for a setting that
     * cannot be used. The host is told the size (dwMaxCCIDMessageLength). */
    bool configure(const CH32RVUsbCcidConfig &config);
    /* The message size in use: messageBytes, or what 0 is decided to (for the
     * controller begin() chose; before begin(), for the fastest one). */
    size_t messageCapacity() const;

    /* Put a card in the slot, answering IccPowerOn with this ATR (2..33
     * bytes), and tell the host. */
    bool insertCard(const uint8_t *atr, size_t length);
    /* False on a reader that is not removable. */
    bool removeCard();
    bool cardPresent() const { return _cardPresent; }
    bool cardPowered() const { return _cardPowered; }
    size_t atr(uint8_t *buffer, size_t capacity) const;

    void onApdu(ApduCallback cb) { _onApdu = cb; }
    void onEscape(EscapeCallback cb) { _onEscape = cb; }
    void onPower(PowerCallback cb) { _onPower = cb; deliverWith(deliverThis); }

    /* The host has the interface configured. */
    bool mounted() const;
    /* Diagnostics: messages answered, XfrBlock exchanges, the last message type. */
    uint32_t commandCount() const { return _commandCount; }
    uint32_t apduCount() const { return _apduCount; }
    uint8_t lastMessageType() const { return _lastMessageType; }


protected:
    void usbReset() override;
    void usbConfigured(CH32RVUsbSpeed speed) override;
    bool usbControl(CH32RVUsbControlStage stage, const CH32RVUsbSetup &setup) override;
    void usbTransferred(uint8_t address, uint16_t length) override;
    size_t usbDeliver();
    static size_t deliverThis(CH32RVUsbDeviceFunction &f) { return static_cast<CH32RVUsbDeviceCcid &>(f).usbDeliver(); }

private:
    friend struct CH32RVUsbDeviceCcidDescriptor;   /* its descriptor, CH32RVUsbDeviceCcid.cpp */
    /* For the USB stack's callbacks. */
    void handleMessage(const uint8_t *message, size_t length);
    void handleOverrun(uint8_t messageType, uint8_t slot, uint8_t sequence);
    void handleAbort(uint8_t slot, uint8_t sequence);
    void handleNotifyComplete();
    void handleBusAttached();
    void handleBusDetached();
    void writeHeader(uint8_t messageType, uint32_t dataLength, uint8_t slot, uint8_t sequence, uint8_t icc,
                     uint8_t commandStatus, uint8_t error, uint8_t parameter);
    void sendStatus(uint8_t messageType, uint8_t slot, uint8_t sequence, uint8_t commandStatus, uint8_t error,
                    uint8_t parameter);
    void sendData(uint8_t messageType, uint8_t slot, uint8_t sequence, const uint8_t *data, size_t length,
                  uint8_t parameter);
    uint8_t iccStatus() const;
    void notifySlotState();

    ApduCallback _onApdu = nullptr;
    EscapeCallback _onEscape = nullptr;
    PowerCallback _onPower = nullptr;
    bool _powerPending = false;     /* the host powered the card on or off */
    uint8_t _atr[CH32RV_USB_DEVICE_CCID_MAX_ATR] = {};
    uint8_t _atrLength = 0;
    volatile bool _cardPresent = false;
    volatile bool _cardPowered = false;
    volatile bool _notifyPending = false;
    bool _aborted = false;
    uint32_t _commandCount = 0;
    uint32_t _apduCount = 0;
    uint8_t _lastMessageType = 0;
};
