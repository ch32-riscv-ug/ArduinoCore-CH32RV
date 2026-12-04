/* CH32RVSoftUsbDevice's HID input classes (CH32RVSoftUsbDeviceHid.h). */
#include "CH32RVSoftUsbDeviceHid.h"
#include "internal/softusb_config.h"

#ifdef CH32RV_SOFTUSB_SUPPORTED
#include "internal/softusb_internal.h"
#endif

namespace {

/* An interface of its own: the interface (its number and the endpoint's put in by the device), the HID descriptor,
 * the interrupt IN endpoint (8 bytes, every 10 ms: a low-speed device's least). */
#define CH32RV_SOFTUSB_HID_ITF(subclass, protocol, report)                                                       \
    {9, 4, 0, 0, 1, 3, (subclass), (protocol), 0, 9, 0x21, 0x11, 0x01, 0, 1, 0x22, sizeof(report), 0,           \
     7, 5, 0x81, 3, 8, 0, 10}
constexpr uint8_t ENDPOINT_OFFSET = 20;

/* CH32RVUsbDevice's, byte for byte: the boot keyboard, its LEDs as the output report. */
const uint8_t keyboard_report[] = {
    0x05, 0x01, 0x09, 0x06, 0xa1, 0x01,             /* Generic Desktop, Keyboard, Application */
    0x05, 0x07, 0x19, 0xe0, 0x29, 0xe7, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,             /* modifier bits */
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,             /* reserved byte */
    0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x95, 0x05, 0x75, 0x01,
    0x91, 0x02,                                     /* LEDs Num..Kana */
    0x95, 0x01, 0x75, 0x03, 0x91, 0x01,             /* LED padding */
    0x05, 0x07, 0x19, 0x00, 0x29, 0xff, 0x15, 0x00, 0x25, 0xff,
    0x75, 0x08, 0x95, 0x06, 0x81, 0x00,             /* six key slots */
    0xc0,
};
/* CH32RVUsbDevice's, byte for byte: buttons 1-5, X, Y, the wheel; the boot mouse is its first 3 bytes. */
const uint8_t mouse_report[] = {
    0x05, 0x01, 0x09, 0x02, 0xa1, 0x01,             /* Generic Desktop, Mouse, Application */
    0x09, 0x01, 0xa1, 0x00,                         /* Pointer, Physical */
    0x05, 0x09, 0x19, 0x01, 0x29, 0x05, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x05, 0x75, 0x01, 0x81, 0x02,             /* buttons 1-5 */
    0x95, 0x01, 0x75, 0x03, 0x81, 0x01,             /* padding */
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7f,
    0x75, 0x08, 0x95, 0x03, 0x81, 0x06,             /* X, Y, wheel (relative) */
    0xc0, 0xc0,
};
/* CH32RVUsbDevice's in 8 bytes: the same axes, the hat in 4 bits, 12 buttons. */
const uint8_t gamepad_report[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01,             /* Generic Desktop, Game Pad */
    0x15, 0x81, 0x25, 0x7f,
    0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x09, 0x33, 0x09, 0x34,
    0x75, 0x08, 0x95, 0x06, 0x81, 0x02,             /* X Y Z Rz Rx Ry */
    0x15, 0x01, 0x25, 0x08, 0x35, 0x00, 0x46, 0x3b, 0x01, 0x65, 0x14,
    0x09, 0x39, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42, /* hat switch 1..8, Null: 0 is centre */
    0x65, 0x00, 0x45, 0x01,                         /* no unit, Physical Maximum 1 for the buttons */
    0x05, 0x09, 0x19, 0x01, 0x29, 0x0c, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x0c, 0x81, 0x02,             /* 12 buttons */
    0xc0,
};
/* CH32RVUsbDevice's, without the report ID. */
const uint8_t consumer_report[] = {
    0x05, 0x0c, 0x09, 0x01, 0xa1, 0x01,             /* Consumer, Consumer Control */
    0x15, 0x00, 0x26, 0xff, 0x03, 0x19, 0x00, 0x2a, 0xff, 0x03,
    0x75, 0x10, 0x95, 0x01, 0x81, 0x00,
    0xc0,
};
const uint8_t system_report[] = {
    0x05, 0x01, 0x09, 0x80, 0xa1, 0x01,             /* Generic Desktop, System Control */
    0x15, 0x01, 0x25, 0x03, 0x19, 0x81, 0x29, 0x83, /* selectors 1..3: System Power Down .. Wake Up */
    0x75, 0x08, 0x95, 0x01, 0x81, 0x00,             /* 0 is no item */
    0xc0,
};
const uint8_t keyboard_itf[25] = CH32RV_SOFTUSB_HID_ITF(1, 1, keyboard_report);
const uint8_t mouse_itf[25] = CH32RV_SOFTUSB_HID_ITF(1, 2, mouse_report);
/* No boot protocol: the gamepad's, consumer and system control's, a custom one's (wDescriptorLength is put in by the
 * device from the type's). */
const uint8_t plain_itf[25] = CH32RV_SOFTUSB_HID_ITF(0, 0, gamepad_report);

}  // namespace

/* The hooks the device calls (CH32RVSoftUsbFunctionType), from the software interrupt. */
struct CH32RVSoftUsbHidCore {
    static bool setup(CH32RVSoftUsbDeviceFunction &f, const uint8_t *s)
    {
        CH32RVSoftUsbDeviceHidClass &h = static_cast<CH32RVSoftUsbDeviceHidClass &>(f);
        const uint8_t type = s[0], req = s[1];
        const uint16_t wlen = (uint16_t)(s[6] | (s[7] << 8));
        if (type == 0xa1) {
            static const uint8_t idle = 0;
            if (req == 0x01 && s[3] == 1) {        /* GET_REPORT(input): the state as it stands */
                SoftUsbDevice.reply(h._input, h._inputLength, wlen);
            } else if (req == 0x02) {              /* GET_IDLE: reports go when they change */
                SoftUsbDevice.reply(&idle, 1, wlen);
            } else if (req == 0x03) {              /* GET_PROTOCOL */
                SoftUsbDevice.reply(&h._protocol, 1, wlen);
            } else {
                return false;
            }
            return true;
        }
        if (type == 0x21 && (req == 0x09 || req == 0x0a || req == 0x0b)) {
            if (req == 0x0b) {
                h._protocol = s[2] ? 1 : 0;        /* SET_PROTOCOL */
            }
            SoftUsbDevice.statusIn();              /* SET_REPORT's data follows (outData), SET_IDLE */
            return true;
        }
        return false;
    }
    static void reset(CH32RVSoftUsbDeviceFunction &f)
    {
        CH32RVSoftUsbDeviceHidClass &h = static_cast<CH32RVSoftUsbDeviceHidClass &>(f);
        h._protocol = 1;                           /* the report protocol until a BIOS asks for boot */
        h._output = 0;
    }
#ifdef CH32RV_SOFTUSB_SUPPORTED
    static void out(CH32RVSoftUsbDeviceFunction &f, const uint32_t *raw, int bits)
    {
        /* SET_REPORT(output)'s data: its first byte (a keyboard's LEDs), when its CRC holds */
        uint8_t b[12];
        const int n = ch32rv_softusb::unstuff(raw, bits, b, sizeof b);
        if (n >= 4 && ch32rv_softusb::crc16(b + 1, n - 3) == (uint16_t)(b[n - 2] | (b[n - 1] << 8))) {
            static_cast<CH32RVSoftUsbDeviceHidClass &>(f)._output = b[1];
        }
    }
#else
    static void out(CH32RVSoftUsbDeviceFunction &, const uint32_t *, int) {}
#endif
};

namespace {
#define CH32RV_SOFTUSB_HID_TYPE(itf, report)                                                                     \
    {itf, sizeof itf, ENDPOINT_OFFSET, report, sizeof report, CH32RVSoftUsbHidCore::setup, CH32RVSoftUsbHidCore::out, \
     nullptr, CH32RVSoftUsbHidCore::reset}
const CH32RVSoftUsbFunctionType keyboard_type = CH32RV_SOFTUSB_HID_TYPE(keyboard_itf, keyboard_report);
const CH32RVSoftUsbFunctionType mouse_type = CH32RV_SOFTUSB_HID_TYPE(mouse_itf, mouse_report);
const CH32RVSoftUsbFunctionType gamepad_type = CH32RV_SOFTUSB_HID_TYPE(plain_itf, gamepad_report);
const CH32RVSoftUsbFunctionType consumer_type = CH32RV_SOFTUSB_HID_TYPE(plain_itf, consumer_report);
const CH32RVSoftUsbFunctionType system_type = CH32RV_SOFTUSB_HID_TYPE(plain_itf, system_report);
}  // namespace

CH32RVSoftUsbDeviceHidClass::CH32RVSoftUsbDeviceHidClass(const CH32RVSoftUsbFunctionType &type, const void *input,
                                                         uint8_t inputLength)
    : CH32RVSoftUsbDeviceFunction(type), _input((const uint8_t *)input), _inputLength(inputLength)
{
}

bool CH32RVSoftUsbDeviceHidClass::sendInput(uint8_t length, uint32_t timeoutMs)
{
    const uint32_t from = millis();
    while (device().interruptInBusy(endpoint())) {
        if (!device().configured() || millis() - from >= timeoutMs) {
            return false;
        }
    }
    return device().sendInterruptIn(endpoint(), _packet, _input, length);
}

/* ---------------------------------------------------------- keyboard */
CH32RVSoftUsbDeviceHidKeyboard::CH32RVSoftUsbDeviceHidKeyboard()
    : CH32RVSoftUsbDeviceHidClass(keyboard_type, &_report, sizeof _report)
{
}

bool CH32RVSoftUsbDeviceHidKeyboard::sendReport(const CH32RVUsbDeviceBootKeyboardReport &report, uint32_t timeoutMs)
{
    _report = report;
    return sendInput(sizeof _report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidKeyboard::pressUsage(uint8_t usage, uint8_t modifiers, uint32_t holdMs)
{
    (void)holdMs;
    _report.modifiers = modifiers;
    _report.keys[0] = usage;
    return sendInput(sizeof _report, 100);
}

bool CH32RVSoftUsbDeviceHidKeyboard::pressKey(char key, uint32_t timeoutMs)
{
    uint8_t usage = 0, modifiers = 0;
    if (!asciiToUsage(key, usage, modifiers)) {
        return false;
    }
    _report.modifiers = modifiers;
    _report.keys[0] = usage;
    return sendInput(sizeof _report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidKeyboard::tapUsage(uint8_t usage, uint8_t modifiers, uint32_t holdMs)
{
    if (!pressUsage(usage, modifiers)) {
        return false;
    }
    delay(holdMs);
    return releaseAll();
}

bool CH32RVSoftUsbDeviceHidKeyboard::tapKey(char key, uint32_t holdMs)
{
    uint8_t usage = 0, modifiers = 0;
    if (!asciiToUsage(key, usage, modifiers)) {
        return false;
    }
    return tapUsage(usage, modifiers, holdMs);
}

bool CH32RVSoftUsbDeviceHidKeyboard::write(const char *text, uint32_t interKeyDelayMs)
{
    if (!text) {
        return false;
    }
    for (const char *p = text; *p; p++) {
        if (!tapKey(*p)) {
            return false;
        }
        if (interKeyDelayMs) {
            delay(interKeyDelayMs);
        }
    }
    return true;
}

bool CH32RVSoftUsbDeviceHidKeyboard::releaseUsage(uint8_t usage, uint32_t timeoutMs)
{
    for (uint8_t &k : _report.keys) {
        if (k == usage) {
            k = 0;
        }
    }
    return sendInput(sizeof _report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidKeyboard::releaseAll(uint32_t timeoutMs)
{
    _report = CH32RVUsbDeviceBootKeyboardReport();
    return sendInput(sizeof _report, timeoutMs);
}

const CH32RVUsbDeviceKeyboardLayout &CH32RVSoftUsbDeviceHidKeyboard::layout() const
{
    return _layout ? *_layout : CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_EN_US;
}

CH32RVUsbDeviceHidKeyboardOutputReport CH32RVSoftUsbDeviceHidKeyboard::ledState() const
{
    CH32RVUsbDeviceHidKeyboardOutputReport report;
    report.setLeds(output());
    return report;
}

bool CH32RVSoftUsbDeviceHidKeyboard::asciiToUsage(char key, uint8_t &usage, uint8_t &modifiers) const
{
    const CH32RVUsbDeviceKeyboardLayout &l = layout();
    const uint16_t c = (uint8_t)key;
    for (uint8_t col = 0; col < 4; col++) {        /* unshifted, Shift, AltGr, AltGr+Shift: the plainest first */
        for (uint16_t k = 0; k < l.entries; k++) {
            if (l.table[k][col] == c) {
                static const uint8_t mods[4] = {0, CH32RV_USB_DEVICE_MOD_LEFT_SHIFT, CH32RV_USB_DEVICE_MOD_RIGHT_ALT,
                                                CH32RV_USB_DEVICE_MOD_RIGHT_ALT | CH32RV_USB_DEVICE_MOD_LEFT_SHIFT};
                usage = (uint8_t)k;
                modifiers = mods[col];
                return true;
            }
        }
    }
    return false;
}

/* ---------------------------------------------------------- mouse */
CH32RVSoftUsbDeviceHidMouse::CH32RVSoftUsbDeviceHidMouse() : CH32RVSoftUsbDeviceHidClass(mouse_type, &_report, sizeof _report)
{
}

bool CH32RVSoftUsbDeviceHidMouse::sendReport(const CH32RVUsbDeviceBootMouseReport &report, uint32_t timeoutMs)
{
    _report = report;
    return sendInput(protocol() ? sizeof _report : 3, timeoutMs);   /* the boot mouse: no wheel */
}

bool CH32RVSoftUsbDeviceHidMouse::sendState(uint32_t timeoutMs) { return move(0, 0, 0, _report.buttons, timeoutMs); }

bool CH32RVSoftUsbDeviceHidMouse::move(int8_t x, int8_t y, int8_t wheel, uint8_t buttons, uint32_t timeoutMs)
{
    CH32RVUsbDeviceBootMouseReport report;
    report.buttons = buttons;
    report.x = x;
    report.y = y;
    report.wheel = wheel;
    return sendReport(report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidMouse::wheel(int8_t wheel, uint32_t timeoutMs)
{
    return move(0, 0, wheel, _report.buttons, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidMouse::press(uint8_t buttons, uint32_t timeoutMs)
{
    return move(0, 0, 0, (uint8_t)(_report.buttons | buttons), timeoutMs);
}

bool CH32RVSoftUsbDeviceHidMouse::release(uint8_t buttons, uint32_t timeoutMs)
{
    return move(0, 0, 0, (uint8_t)(_report.buttons & ~buttons), timeoutMs);
}

bool CH32RVSoftUsbDeviceHidMouse::releaseAll(uint32_t timeoutMs) { return move(0, 0, 0, 0, timeoutMs); }

bool CH32RVSoftUsbDeviceHidMouse::click(uint8_t button, uint32_t holdMs)
{
    if (!press(button)) {
        return false;
    }
    delay(holdMs);
    return release(button);
}

/* ---------------------------------------------------------- gamepad */
CH32RVSoftUsbDeviceHidGamepad::CH32RVSoftUsbDeviceHidGamepad()
    : CH32RVSoftUsbDeviceHidClass(gamepad_type, _report, sizeof _report), _report{}
{
}

bool CH32RVSoftUsbDeviceHidGamepad::send(int8_t x, int8_t y, int8_t z, int8_t rz, int8_t rx, int8_t ry, uint8_t hat,
                                         uint32_t buttons, uint32_t timeoutMs)
{
    _report[0] = (uint8_t)x;
    _report[1] = (uint8_t)y;
    _report[2] = (uint8_t)z;
    _report[3] = (uint8_t)rz;
    _report[4] = (uint8_t)rx;
    _report[5] = (uint8_t)ry;
    _report[6] = (uint8_t)((hat & 0x0fu) | (buttons & 0x0fu) << 4);
    _report[7] = (uint8_t)(buttons >> 4);
    return sendInput(sizeof _report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidGamepad::sendReport(const CH32RVUsbDeviceGamepadReport &r, uint32_t timeoutMs)
{
    return send(r.x, r.y, r.z, r.rz, r.rx, r.ry, r.hat, r.buttons, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidGamepad::releaseAll(uint32_t timeoutMs)
{
    return send(0, 0, 0, 0, 0, 0, CH32RV_USB_DEVICE_GAMEPAD_HAT_CENTER, 0, timeoutMs);
}

/* ---------------------------------------------------------- consumer control */
CH32RVSoftUsbDeviceHidConsumerControl::CH32RVSoftUsbDeviceHidConsumerControl()
    : CH32RVSoftUsbDeviceHidClass(consumer_type, _report, sizeof _report), _report{}
{
}

bool CH32RVSoftUsbDeviceHidConsumerControl::sendUsage(uint16_t usage, uint32_t timeoutMs)
{
    _report[0] = (uint8_t)usage;
    _report[1] = (uint8_t)(usage >> 8);
    return sendInput(sizeof _report, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidConsumerControl::press(uint16_t usage, uint32_t timeoutMs) { return sendUsage(usage, timeoutMs); }

bool CH32RVSoftUsbDeviceHidConsumerControl::release(uint32_t timeoutMs) { return sendUsage(0, timeoutMs); }

bool CH32RVSoftUsbDeviceHidConsumerControl::click(uint16_t usage, uint32_t holdMs)
{
    if (!press(usage)) {
        return false;
    }
    delay(holdMs);
    return release();
}

/* ---------------------------------------------------------- system control */
CH32RVSoftUsbDeviceHidSystemControl::CH32RVSoftUsbDeviceHidSystemControl()
    : CH32RVSoftUsbDeviceHidClass(system_type, &_selector, 1)
{
}

bool CH32RVSoftUsbDeviceHidSystemControl::sendUsage(uint8_t usage, uint32_t timeoutMs)
{
    if (usage && (usage < CH32RV_USB_DEVICE_SYSTEM_CONTROL_POWER_OFF || usage > CH32RV_USB_DEVICE_SYSTEM_CONTROL_WAKE_HOST)) {
        return false;
    }
    _usage = usage;
    _selector = usage ? (uint8_t)(usage - CH32RV_USB_DEVICE_SYSTEM_CONTROL_POWER_OFF + 1) : 0;
    return sendInput(1, timeoutMs);
}

bool CH32RVSoftUsbDeviceHidSystemControl::press(uint8_t usage, uint32_t timeoutMs) { return sendUsage(usage, timeoutMs); }

bool CH32RVSoftUsbDeviceHidSystemControl::release(uint32_t timeoutMs) { return sendUsage(0, timeoutMs); }

bool CH32RVSoftUsbDeviceHidSystemControl::click(uint8_t usage, uint32_t holdMs)
{
    if (!press(usage)) {
        return false;
    }
    delay(holdMs);
    return release();
}

/* ---------------------------------------------------------- custom */
CH32RVSoftUsbDeviceHidCustom::CH32RVSoftUsbDeviceHidCustom(const uint8_t *reportDescriptor,
                                                           uint16_t reportDescriptorLength)
    : CH32RVSoftUsbDeviceHidClass(_ownType, _report, 0),
      _ownType{plain_itf, sizeof plain_itf, ENDPOINT_OFFSET, reportDescriptor, reportDescriptorLength,
               CH32RVSoftUsbHidCore::setup, CH32RVSoftUsbHidCore::out, nullptr, CH32RVSoftUsbHidCore::reset},
      _report{}
{
}

bool CH32RVSoftUsbDeviceHidCustom::sendReport(const void *data, size_t length, uint8_t reportId, uint32_t timeoutMs)
{
    const size_t n = length + (reportId ? 1u : 0u);
    if (n > sizeof _report) {
        return false;
    }
    /* Wait for the one before first: GET_REPORT reads the bytes as they stand. */
    const uint32_t from = millis();
    while (!ready()) {
        if (!device().configured() || millis() - from >= timeoutMs) {
            return false;
        }
    }
    uint8_t *p = _report;
    if (reportId) {
        *p++ = reportId;
    }
    memcpy(p, data, length);
    setInputLength((uint8_t)n);
    return sendInput((uint8_t)n, timeoutMs);
}
