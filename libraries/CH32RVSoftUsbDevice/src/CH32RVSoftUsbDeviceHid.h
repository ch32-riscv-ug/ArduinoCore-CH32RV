/* CH32RVSoftUsbDevice's HID classes: a keyboard, a mouse, a gamepad, consumer control (media keys), system control
 * and a custom report descriptor, in CH32RVUsbDevice's shape (the same function names, report types and constants:
 * CH32RVUsbDeviceTypes.h, in the core). Not here: NKRO (a 29-byte report) and the vendor data channel (SerialSoftUSB
 * is that). Experimental.
 *
 *     #include <CH32RVSoftUsbDeviceHid.h>
 *     CH32RVSoftUsbDeviceHidKeyboard keyboard;      // declared: on SoftUsbDevice
 *     void setup() { SoftUsbDevice.begin(); }       // or SerialSoftUSB.begin() beside it
 *     void loop()  { keyboard.write("hello\n"); delay(5000); }
 *
 * Each class is an interface of its own with its own interrupt IN endpoint, its report descriptor without a report
 * ID: a keyboard or a mouse is a boot device (a PC's BIOS takes it). A low-speed device has two interrupt
 * endpoints, so two of these functions per device - SerialSoftUSB and one class, or two classes. A report is at most
 * 8 bytes (a low-speed packet): the gamepad has 12 buttons (CH32RVUsbDevice's has 32). The host takes a report every
 * 10 ms at the most (it asks every 8 to 10 ms); a send waits for the one before it, up to its timeout. */
#pragma once

#include <Arduino.h>
#include <CH32RVUsbDeviceTypes.h>
#include "CH32RVSoftUsbDevice.h"

struct CH32RVSoftUsbHidCore;

/* Base of the HID classes: the HID class requests and the interrupt IN reports. */
class CH32RVSoftUsbDeviceHidClass : public CH32RVSoftUsbDeviceFunction {
public:
    /* CH32RVUsbDeviceHidClass::begin(): nothing to do here - the device begins. */
    bool begin() { return true; }
    /* 1 report protocol, 0 boot protocol (a BIOS). */
    uint8_t protocol() const { return _protocol; }
    /* The last report has gone to the host: a send now goes out without waiting. */
    bool ready() const { return !device().interruptInBusy(endpoint()); }

protected:
    CH32RVSoftUsbDeviceHidClass(const CH32RVSoftUsbFunctionType &type, const void *input, uint8_t inputLength);
    /* The class's input report (its state, `input` at construction) as the next interrupt IN packet: `length`
     * bytes of it, after the one before has gone (up to timeoutMs). false: not configured, or the timeout. */
    bool sendInput(uint8_t length, uint32_t timeoutMs);
    uint8_t output() const { return _output; }
    void setInputLength(uint8_t length) { _inputLength = length; }

private:
    friend struct CH32RVSoftUsbHidCore;
    CH32RVSoftUsbPacket _packet;
    const uint8_t *_input;
    uint8_t _inputLength;
    uint8_t _protocol = 1;
    volatile uint8_t _output = 0;   /* SET_REPORT(output)'s first byte: a keyboard's LEDs */
};

/* ---------------------------------------------------------- keyboard */
class CH32RVSoftUsbDeviceHidKeyboard : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidKeyboard();

    bool sendReport(const CH32RVUsbDeviceBootKeyboardReport &report, uint32_t timeoutMs = 100);
    bool pressUsage(uint8_t usage, uint8_t modifiers = 0, uint32_t holdMs = 10);
    bool pressKey(char key, uint32_t timeoutMs = 100);
    bool tapUsage(uint8_t usage, uint8_t modifiers = 0, uint32_t holdMs = 10);
    bool tapKey(char key, uint32_t holdMs = 10);
    /* Type text with the current layout. Characters the layout cannot type stop it with false. */
    bool write(const char *text, uint32_t interKeyDelayMs = 5);
    bool releaseUsage(uint8_t usage, uint32_t timeoutMs = 100);
    bool releaseAll(uint32_t timeoutMs = 100);
    /* The host's keyboard layout, which decides the keys write() / tapKey() / pressKey() press:
     * CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP and so on (1 KB of flash each, linked when named). US by default. */
    void setLayout(const CH32RVUsbDeviceKeyboardLayout &layout) { _layout = &layout; }
    const CH32RVUsbDeviceKeyboardLayout &layout() const;
    /* Lock LEDs as the host last set them. */
    CH32RVUsbDeviceHidKeyboardOutputReport ledState() const;

private:
    bool asciiToUsage(char key, uint8_t &usage, uint8_t &modifiers) const;
    CH32RVUsbDeviceBootKeyboardReport _report;
    const CH32RVUsbDeviceKeyboardLayout *_layout = nullptr;
};

/* ---------------------------------------------------------- mouse */
class CH32RVSoftUsbDeviceHidMouse : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidMouse();

    bool sendReport(const CH32RVUsbDeviceBootMouseReport &report, uint32_t timeoutMs = 100);
    bool sendState(uint32_t timeoutMs = 100);
    bool move(int8_t x, int8_t y, int8_t wheel = 0, uint8_t buttons = 0, uint32_t timeoutMs = 100);
    bool wheel(int8_t wheel, uint32_t timeoutMs = 100);
    bool press(uint8_t buttons, uint32_t timeoutMs = 100);
    bool release(uint8_t buttons, uint32_t timeoutMs = 100);
    bool releaseAll(uint32_t timeoutMs = 100);
    bool click(uint8_t button, uint32_t holdMs = 10);
    uint8_t buttons() const { return _report.buttons; }

private:
    CH32RVUsbDeviceBootMouseReport _report;
};

/* ---------------------------------------------------------- gamepad */
/* Six axes (X Y Z Rz Rx Ry, -127..127), the hat (CH32RV_USB_DEVICE_GAMEPAD_HAT_*) and buttons 1 to 12 (bits 0 to
 * 11 of `buttons`; the rest are not sent): 8 bytes, a low-speed packet. */
class CH32RVSoftUsbDeviceHidGamepad : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidGamepad();

    bool sendReport(const CH32RVUsbDeviceGamepadReport &report, uint32_t timeoutMs = 100);
    bool send(int8_t x, int8_t y, int8_t z, int8_t rz, int8_t rx, int8_t ry, uint8_t hat, uint32_t buttons,
              uint32_t timeoutMs = 100);
    bool releaseAll(uint32_t timeoutMs = 100);

private:
    uint8_t _report[8];
};

/* ---------------------------------------------------------- consumer control */
/* Media keys: CH32RV_USB_DEVICE_CONSUMER_CONTROL_VOLUME_UP and other Consumer page usages (0..0x3FF). */
class CH32RVSoftUsbDeviceHidConsumerControl : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidConsumerControl();

    bool press(uint16_t usage, uint32_t timeoutMs = 100);
    bool release(uint32_t timeoutMs = 100);
    bool click(uint16_t usage, uint32_t holdMs = 10);
    bool sendUsage(uint16_t usage, uint32_t timeoutMs = 100);
    uint16_t usage() const { return (uint16_t)(_report[0] | _report[1] << 8); }

private:
    uint8_t _report[2];
};

/* ---------------------------------------------------------- system control */
/* CH32RV_USB_DEVICE_SYSTEM_CONTROL_POWER_OFF / _STANDBY / _WAKE_HOST. */
class CH32RVSoftUsbDeviceHidSystemControl : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidSystemControl();

    bool press(uint8_t usage, uint32_t timeoutMs = 100);
    bool release(uint32_t timeoutMs = 100);
    bool click(uint8_t usage, uint32_t holdMs = 10);
    /* false for a usage other than those three (0 releases). */
    bool sendUsage(uint8_t usage, uint32_t timeoutMs = 100);
    uint8_t usage() const { return _usage; }

private:
    uint8_t _usage = 0;
    uint8_t _selector = 0;   /* the report: the usage as the descriptor's selector 1..3, 0 none */
};

/* ---------------------------------------------------------- custom */
/* Your own report descriptor (kept in flash or RAM while the device runs), on an interface of its own. Input reports
 * up to 8 bytes, the report ID included when the descriptor declares IDs. */
class CH32RVSoftUsbDeviceHidCustom : public CH32RVSoftUsbDeviceHidClass {
public:
    CH32RVSoftUsbDeviceHidCustom(const uint8_t *reportDescriptor, uint16_t reportDescriptorLength);

    /* `length` bytes of `data` as an input report, after `reportId` when it is not 0. false: more than 8 bytes. */
    bool sendReport(const void *data, size_t length, uint8_t reportId = 0, uint32_t timeoutMs = 100);

private:
    CH32RVSoftUsbFunctionType _ownType;   /* its report descriptor: a type of its own */
    uint8_t _report[8];
};
