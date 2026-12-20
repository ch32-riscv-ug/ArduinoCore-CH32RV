/* CH32RVUsbHost: HID (keyboards, mice, consumer / system control, gamepads,
 * vendor reports): the interfaces, their report descriptors and interrupt
 * endpoints, and the reports turned into EspUsbHost's events. */
#include "internal/CH32RVUsbHostInternal.h"

#include <string.h>

#include "internal/CH32RVUsbHostHidLayout.h"

#if CH32RV_USB_HOST_STACK

void (*ch32rv_usb_host_hid_fields_parse)(uint8_t slot, const uint8_t *descriptor, uint16_t length);
size_t (*ch32rv_usb_host_hid_fields_decode)(uint8_t slot, uint8_t reportId, const uint8_t *body, size_t length,
                                            const CH32RVUsbHostHIDFieldValue **fields);
void (*ch32rv_usb_host_hid_fields_drop)(uint8_t slot);

namespace {

#define HID_INTERFACES 4
#define HID_REPORT_MAX CH32RV_USB_HOST_MAX_PACKET

#define HID_PAGE_DESKTOP 0x01
#define HID_PAGE_CONSUMER 0x0C
#define HID_USAGE_JOYSTICK 0x04
#define HID_USAGE_GAMEPAD 0x05
#define HID_USAGE_KEYBOARD 0x06
#define HID_USAGE_MOUSE 0x02
#define HID_USAGE_SYSTEM_CONTROL 0x80
#define HID_ITF_PROTOCOL_KEYBOARD 1
#define HID_ITF_PROTOCOL_MOUSE 2
#define HID_REQ_GET_REPORT 0x01
#define HID_REQ_SET_IDLE 0x0A
#define HID_REQ_SET_REPORT 0x09
#define HID_REQ_SET_PROTOCOL 0x0B

/* One top-level application collection of a report descriptor. */
struct ReportInfo {
    uint8_t report_id;
    uint8_t usage;
    uint16_t usage_page;
    bool leds;                               /* has an output on the LED page (a keyboard's lock lights) */
};

/* Where a keyboard's keys sit in its report, learned from the report
 * descriptor: the modifier field (eight 1-bit usages E0..E7) and the keys - an
 * array of 8-bit codes (the boot layout and most 6-key ones) or a bitmap of
 * 1-bit usages (NKRO). Bit offsets into the report's body (after its ID). */
struct KbdLayout {
    uint8_t reportId;
    uint8_t kind;                            /* 0 not learned, KBD_ARRAY, KBD_BITMAP */
    uint8_t count;                           /* array entries, or bitmap bits (up to 255) */
    uint8_t first;                           /* the bitmap's first usage */
    uint16_t modBit;                         /* 0xFFFF: no modifier field */
    uint16_t keysBit;
};
enum : uint8_t { KBD_ARRAY = 1, KBD_BITMAP = 2 };

/* One mounted HID interface. */
struct HidItf {
    bool mounted;
    uint8_t daddr, itf, protocol;            /* itf protocol: 1 keyboard, 2 mouse */
    uint8_t subclass;
    uint8_t epIn, epOut;
    uint16_t mpsIn;
    uint16_t descriptorLength;               /* the report descriptor's */
    volatile bool inBusy, outBusy;
    uint16_t held;                           /* a report left in `in`: the queue was full */
    bool descriptorPending;                  /* onHIDReportDescriptor() still due */
    uint8_t reportCount;
    ReportInfo reports[CH32RV_USB_HOST_HID_REPORTS];
    CH32RVUsbHostMouseReportLayout mouse;
    KbdLayout kbd;
    uint8_t lastKeyMap[32];                  /* keys 0 .. 255 down at the last report, modifiers at E0 .. E7 */
    uint16_t lastMouseButtons;
    uint16_t lastConsumer;
    uint8_t lastSystem;
    uint8_t lastGamepad[16];
    uint8_t lastGamepadLength;
    uint8_t leds;                            /* what setKeyboardLeds() last sent */
    uint8_t in[HID_REPORT_MAX] __attribute__((aligned(4)));
    uint8_t out[HID_REPORT_MAX] __attribute__((aligned(4)));
};
HidItf hids[HID_INTERFACES];

/* Reports wait here for deliverEvents(), which turns them into the sketch's
 * callbacks. While the queue is full the interface's endpoint is not armed
 * again: the device keeps its reports until there is room. */
struct Queued {
    uint8_t idx;
    uint16_t length;
    uint8_t data[HID_REPORT_MAX];
};
#define QUEUE 4
Queued queue[QUEUE];
volatile uint8_t q_head, q_tail;

CH32RVUsbHost::KeyboardCallback keyboard_cb;
bool keyboard_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::KeyboardStateCallback keyboard_state_cb;
bool keyboard_state_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::MouseCallback mouse_cb;
bool mouse_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::ConsumerControlCallback consumer_cb;
bool consumer_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::SystemControlCallback system_cb;
bool system_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::GamepadCallback gamepad_cb;
bool gamepad_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::HIDVendorInputCallback vendor_cb;
bool vendor_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::HIDInputCallback input_cb;
bool input_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
CH32RVUsbHost::HIDReportDescriptorCallback descriptor_cb;
bool descriptor_cb_set;   /* set with it: a plain flag the compiler can fold when nothing sets it */
const CH32RVUsbHostKeyboardLayout *layout;

uint16_t hid_open(uint8_t daddr, const uint8_t *itf, uint16_t length);
void hid_configured(uint8_t daddr, uint8_t itf);
size_t hid_deliver(CH32RVUsbHost &host);
void hid_detach(uint8_t daddr);

CH32RVUsbHostGroup hid_group = {hid_open, hid_configured, nullptr, hid_detach, hid_deliver, nullptr};

/* Joins when this file is linked: something in it was called. */
struct Join {
    Join() { ch32rv_usb_host_join(hid_group); }
} join;

const CH32RVUsbHostKeyboardLayout &current_layout()
{
    return layout ? *layout : CH32RV_USB_HOST_KEYBOARD_LAYOUT_EN_US;
}

uint8_t keypad_ascii(uint8_t keycode, bool numLock)
{
    switch (keycode) {
    case 0x54: return '/';
    case 0x55: return '*';
    case 0x56: return '-';
    case 0x57: return '+';
    case 0x58: return '\r';
    case 0x67: return '=';
    default: break;
    }
    if (!numLock) {
        return 0;
    }
    if (keycode >= 0x59 && keycode <= 0x61) {
        return (uint8_t)('1' + (keycode - 0x59));
    }
    return keycode == 0x62 ? '0' : keycode == 0x63 ? '.' : 0;
}

/* EspUsbHost's espUsbHostKeycodeToUnicode(), with the layout as a table. */
uint16_t keycode_unicode(uint8_t keycode, uint8_t modifiers, bool capsLock, bool numLock)
{
    const CH32RVUsbHostKeyboardLayout &l = current_layout();
    if (keycode >= l.size) {
        return 0;
    }
    if ((keycode >= 0x54 && keycode <= 0x63) || keycode == 0x67) {
        return keypad_ascii(keycode, numLock);
    }
    const uint16_t(*table)[4] = l.table;
    const uint8_t shift = (modifiers & 0x22) ? 1 : 0;     /* left / right shift */
    uint8_t effective = shift;
    if (capsLock) {
        const uint16_t base = table[keycode][0];
        uint16_t upper = base;
        if (base >= 'a' && base <= 'z') {
            upper = (uint16_t)(base - 0x20);
        } else if (base >= 0xE0 && base <= 0xFE && base != 0xF7) {
            upper = (uint16_t)(base - 0x20);
        }
        if (upper != base && upper == table[keycode][1]) {
            effective ^= 1u;
        }
    }
    if (modifiers & 0x40) {                               /* AltGr */
        if (shift && table[keycode][3]) {
            return table[keycode][3];
        }
        if (table[keycode][2]) {
            return table[keycode][2];
        }
    }
    return table[keycode][effective];
}

int find_index(uint8_t daddr, uint8_t itf)
{
    for (int i = 0; i < HID_INTERFACES; i++) {
        if (hids[i].mounted && hids[i].daddr == daddr && (itf == 0xFF || hids[i].itf == itf)) {
            return i;
        }
    }
    return -1;
}

/* The first HID interface (of `address`, or any) whose reports include one of
 * `usagePage`; -1 when none. */
int find_by_page(uint8_t address, uint16_t usagePage, uint8_t *reportId)
{
    for (int i = 0; i < HID_INTERFACES; i++) {
        const HidItf &h = hids[i];
        if (!h.mounted || (address != CH32RV_USB_HOST_ANY_ADDRESS && h.daddr != address)) {
            continue;
        }
        for (uint8_t r = 0; r < h.reportCount; r++) {
            if (h.reports[r].usage_page == usagePage ||
                (usagePage == 0xFF00 && h.reports[r].usage_page >= 0xFF00)) {
                *reportId = h.reports[r].report_id;
                return i;
            }
        }
    }
    return -1;
}

template <typename E> void fill_common(E &e, const HidItf &h, const uint8_t *raw, size_t rawLength,
                                       const uint8_t *body, size_t bodyLength)
{
    const CH32RVUsbHostDeviceInfo *d = ch32rv_usb_host_device(h.daddr);
    e.vid = d ? d->vid : 0;
    e.pid = d ? d->pid : 0;
    e.rawData = raw;
    e.rawLength = rawLength;
    e.reportData = body;
    e.reportLength = bodyLength;
    e.address = h.daddr;
    e.interfaceNumber = h.itf;
}

bool bit_of(const uint8_t *d, size_t len, uint32_t bit)
{
    return (bit >> 3) < len && ((d[bit >> 3] >> (bit & 7)) & 1u);
}

/* A keyboard report as the 256-key map (EspUsbHost's normalised form): the
 * learned layout (array or NKRO bitmap), else the 8-byte boot report. False
 * for a report that is no keyboard's, and for ErrorRollOver (too many keys:
 * the last state stands). */
bool key_map(const HidItf &h, const uint8_t *raw, size_t rawLength, const uint8_t *body, size_t len, uint8_t *map)
{
    memset(map, 0, 32);
    const KbdLayout &k = h.kbd;
    uint8_t mods = 0;
    if (k.kind && (k.reportId == 0 || (rawLength && raw[0] == k.reportId))) {
        if (k.modBit != 0xFFFF) {
            for (uint8_t b = 0; b < 8; b++) {
                mods |= (uint8_t)(bit_of(body, len, (uint32_t)k.modBit + b) << b);
            }
        }
        for (uint16_t i = 0; i < k.count; i++) {
            uint16_t key;
            if (k.kind == KBD_ARRAY) {
                const uint32_t at = ((uint32_t)k.keysBit >> 3) + i;
                key = at < len ? body[at] : 0;
                if (key == 1) {
                    return false;               /* ErrorRollOver */
                }
            } else {
                key = bit_of(body, len, (uint32_t)k.keysBit + i) ? (uint16_t)(k.first + i) : 0;
            }
            if (key >= 4 && key <= 0xFF && (key < 0xE0 || k.modBit == 0xFFFF)) {
                map[key >> 3] |= (uint8_t)(1u << (key & 7));
            }
        }
    } else if (len == 8 && !k.kind) {
        mods = body[0];
        for (uint8_t i = 2; i < 8; i++) {
            if (body[i] == 1) {
                return false;
            }
            if (body[i] >= 4) {
                map[body[i] >> 3] |= (uint8_t)(1u << (body[i] & 7));
            }
        }
    } else {
        return false;            /* not a keyboard report of this layout: onHIDInput() has it raw */
    }
    map[0xE0 >> 3] |= mods;      /* the modifiers are keys E0 .. E7 */
    return true;
}

void keyboard_report(HidItf &h, const uint8_t *raw, size_t rawLength, const uint8_t *body, size_t len)
{
    if (!keyboard_cb_set && !keyboard_state_cb_set) {
        return;                  /* folds away in a sketch that takes no keyboard events */
    }
    uint8_t now[32];
    if (!key_map(h, raw, rawLength, body, len, now)) {
        return;
    }
    const bool num = h.leds & CH32RV_USB_HOST_KEYBOARD_LED_NUM_LOCK;
    const bool caps = h.leds & CH32RV_USB_HOST_KEYBOARD_LED_CAPS_LOCK;
    const bool scroll = h.leds & CH32RV_USB_HOST_KEYBOARD_LED_SCROLL_LOCK;
    const uint8_t modifiers = now[0xE0 >> 3];
    const uint8_t lastModifiers = h.lastKeyMap[0xE0 >> 3];
    if (keyboard_cb_set) {
        /* presses, then releases; the modifier keys come as `modifiers` only */
        for (int pass = 0; pass < 2; pass++) {
            for (uint16_t key = 4; key < 0xE0; key++) {
                const uint8_t m = (uint8_t)(1u << (key & 7));
                const bool down = now[key >> 3] & m, was = h.lastKeyMap[key >> 3] & m;
                if (down == was || down != (pass == 0)) {
                    continue;
                }
                CH32RVUsbHostKeyboardEvent e;
                fill_common(e, h, raw, rawLength, body, len);
                e.pressed = pass == 0;
                e.released = pass == 1;
                e.keycode = (uint8_t)key;
                e.modifiers = modifiers;
                e.unicode = keycode_unicode((uint8_t)key, pass == 0 ? modifiers : lastModifiers, caps, num);
                e.ascii = e.unicode <= 0x7F ? (uint8_t)e.unicode : 0;
                e.numLock = num;
                e.capsLock = caps;
                e.scrollLock = scroll;
                keyboard_cb(e);
            }
        }
    }
    if (keyboard_state_cb_set) {
        CH32RVUsbHostKeyboardState st;
        bool changed = false;
        for (uint8_t i = 0; i < 32; i++) {
            st.bitmap[i] = now[i];
            st.changedBitmap[i] = (uint8_t)(now[i] ^ h.lastKeyMap[i]);
            changed = changed || st.changedBitmap[i];
        }
        if (changed) {
            fill_common(st, h, raw, rawLength, body, len);
            st.modifiers = modifiers;
            st.numLock = num;
            st.capsLock = caps;
            st.scrollLock = scroll;
            keyboard_state_cb(st);
        }
    }
    memcpy(h.lastKeyMap, now, 32);
}

void mouse_report(HidItf &h, const uint8_t *raw, size_t rawLength, const uint8_t *body, size_t len)
{
    CH32RVUsbHostMouseEvent e;
    fill_common(e, h, raw, rawLength, body, len);
    CH32RVUsbHostMouseReportValues v;
    if (h.mouse.valid && ch32rvUsbHostDecodeMouseReport(h.mouse, raw, rawLength, v)) {
        e.x = (int16_t)v.x;
        e.y = (int16_t)v.y;
        e.wheel = (int16_t)v.wheel;
        e.pan = (int16_t)v.pan;
        e.buttons = (uint8_t)v.buttons;
    } else if (len >= 3) {                                /* boot mouse */
        e.buttons = body[0];
        e.x = (int8_t)body[1];
        e.y = (int8_t)body[2];
        e.wheel = len > 3 ? (int8_t)body[3] : 0;
        e.pan = len > 4 ? (int8_t)body[4] : 0;
    } else {
        return;
    }
    e.previousButtons = (uint8_t)h.lastMouseButtons;
    e.moved = e.x || e.y || e.wheel || e.pan;
    e.buttonsChanged = e.buttons != e.previousButtons;
    h.lastMouseButtons = e.buttons;
    if (mouse_cb_set && (e.moved || e.buttonsChanged)) {
        mouse_cb(e);
    }
}

void report(uint8_t daddr, uint8_t idx, const uint8_t *raw, uint16_t rawLength)
{
    HidItf &h = hids[idx];
    if (input_cb_set) {
        CH32RVUsbHostHIDInput in;
        const CH32RVUsbHostDeviceInfo *d = ch32rv_usb_host_device(daddr);
        in.address = daddr;
        in.interfaceNumber = h.itf;
        in.vid = d ? d->vid : 0;
        in.pid = d ? d->pid : 0;
        in.protocol = h.protocol;
        in.subclass = h.protocol ? 1 : 0;
        in.data = raw;
        in.length = rawLength;
        input_cb(in);
    }
    /* Which report this is: by ID when the descriptor uses IDs, else the one
     * (or the interface's boot protocol). */
    const ReportInfo *info = nullptr;
    const uint8_t *body = raw;
    size_t len = rawLength;
    const bool ids = h.reportCount && h.reports[0].report_id != 0;
    if (ids && rawLength) {
        for (uint8_t r = 0; r < h.reportCount; r++) {
            if (h.reports[r].report_id == raw[0]) {
                info = &h.reports[r];
            }
        }
        body = raw + 1;
        len = rawLength - 1u;
    } else if (h.reportCount) {
        info = &h.reports[0];
    }
    const uint16_t page = info ? info->usage_page : 0;
    const uint8_t usage = info ? info->usage : 0;
    if ((page == HID_PAGE_DESKTOP && usage == HID_USAGE_KEYBOARD) ||
        (!info && h.protocol == HID_ITF_PROTOCOL_KEYBOARD)) {
        keyboard_report(h, raw, rawLength, body, len);
    } else if ((page == HID_PAGE_DESKTOP && usage == HID_USAGE_MOUSE) ||
               (!info && h.protocol == HID_ITF_PROTOCOL_MOUSE)) {
        mouse_report(h, raw, rawLength, body, len);
    } else if (page == HID_PAGE_CONSUMER && len >= 2) {
        const uint16_t u = (uint16_t)(body[0] | (body[1] << 8));
        if (u != h.lastConsumer && consumer_cb_set) {
            CH32RVUsbHostConsumerControlEvent e;
            fill_common(e, h, raw, rawLength, body, len);
            e.usage = u ? u : h.lastConsumer;
            e.pressed = u != 0;
            e.released = u == 0;
            consumer_cb(e);
        }
        h.lastConsumer = u;
    } else if (page == HID_PAGE_DESKTOP && usage == HID_USAGE_SYSTEM_CONTROL && len >= 1) {
        /* The common descriptor (and the device library's) is an array of
         * selectors 1..3 over Usage 0x81..0x83 (System Power Down / Sleep /
         * Wake Up); the event carries the usage. A device that sends the
         * usage itself passes through. */
        const uint8_t u = body[0] >= 1 && body[0] <= 3 ? (uint8_t)(0x80 + body[0]) : body[0];
        if (u != h.lastSystem && system_cb_set) {
            CH32RVUsbHostSystemControlEvent e;
            fill_common(e, h, raw, rawLength, body, len);
            e.usage = u ? u : h.lastSystem;
            e.pressed = u != 0;
            e.released = u == 0;
            system_cb(e);
        }
        h.lastSystem = u;
    } else if (page == HID_PAGE_DESKTOP && (usage == HID_USAGE_GAMEPAD || usage == HID_USAGE_JOYSTICK)) {
        const size_t n = ch32rv_min(len, sizeof h.lastGamepad);
        const bool changed = n != h.lastGamepadLength || memcmp(body, h.lastGamepad, n) != 0;
        if (gamepad_cb_set && changed) {
            CH32RVUsbHostGamepadEvent e;
            fill_common(e, h, raw, rawLength, body, len);
            if (ch32rv_usb_host_hid_fields_decode) {
                e.fieldCount = ch32rv_usb_host_hid_fields_decode(idx, ids ? raw[0] : 0, body, len, &e.fields);
            }
            e.changed = true;
            gamepad_cb(e);
        }
        memcpy(h.lastGamepad, body, n);
        h.lastGamepadLength = (uint8_t)n;
    } else if (page >= 0xFF00 && vendor_cb_set) {
        CH32RVUsbHostHIDVendorInput e;
        fill_common(e, h, raw, rawLength, body, len);
        vendor_cb(e);
    }
}

/* The top-level application collections of a report descriptor and their
 * report IDs - which report is a keyboard, which a mouse - and where the
 * first keyboard's modifiers and keys sit (KbdLayout). */
uint8_t parse_reports(ReportInfo *out, uint8_t capacity, const uint8_t *d, uint16_t length, KbdLayout &kbd)
{
    uint8_t count = 0;
    uint8_t depth = 0;
    uint16_t page = 0;
    uint8_t usage = 0;
    kbd = KbdLayout();
    kbd.modBit = 0xFFFF;
    bool inKeyboard = false;                    /* inside a top-level keyboard collection */
    uint8_t reportId = 0;
    uint32_t reportSize = 0, reportCount = 0, usageMin = 0;
    uint16_t bit = 0;                           /* the input bits of the current report so far */
    for (uint16_t at = 0; at < length;) {
        const uint8_t prefix = d[at];
        if (prefix == 0xFE) {                       /* long item */
            if (at + 2 >= length) {
                break;
            }
            at = (uint16_t)(at + 3 + d[at + 1]);
            continue;
        }
        static const uint8_t sizes[4] = {0, 1, 2, 4};
        const uint8_t size = sizes[prefix & 3];
        if (at + 1u + size > length) {
            break;
        }
        uint32_t value = 0;
        for (uint8_t i = 0; i < size; i++) {
            value |= (uint32_t)d[at + 1 + i] << (8 * i);
        }
        const uint8_t tag = (uint8_t)(prefix & 0xFC);
        switch (tag) {
        case 0x04:                                  /* Usage Page */
            page = (uint16_t)value;
            break;
        case 0x74:                                  /* Report Size */
            reportSize = value;
            break;
        case 0x94:                                  /* Report Count */
            reportCount = value;
            break;
        case 0x18:                                  /* Usage Minimum */
            usageMin = value;
            break;
        case 0x80:                                  /* Input */
            if ((keyboard_cb_set || keyboard_state_cb_set) && inKeyboard && page == 0x07 && !(value & 1u) &&
                kbd.kind == 0) {
                if ((value & 2u) && reportSize == 1) {          /* variable 1-bit usages */
                    if (usageMin >= 0xE0) {
                        if (kbd.modBit == 0xFFFF) {
                            kbd.modBit = bit;
                            kbd.reportId = reportId;
                        }
                    } else {
                        kbd.kind = KBD_BITMAP;
                        kbd.keysBit = bit;
                        kbd.count = (uint8_t)(reportCount > 255u ? 255u : reportCount);
                        kbd.first = (uint8_t)usageMin;
                        kbd.reportId = reportId;
                    }
                } else if (!(value & 2u) && reportSize == 8) {   /* an array of key codes */
                    kbd.kind = KBD_ARRAY;
                    kbd.keysBit = bit;
                    kbd.count = (uint8_t)(reportCount > 255u ? 255u : reportCount);
                    kbd.reportId = reportId;
                }
            }
            bit = (uint16_t)(bit + reportSize * reportCount);
            usageMin = 0;
            break;
        case 0x90:                                  /* Output */
            if (page == 0x08 && depth && count) {   /* LEDs: mark the report it belongs to */
                for (uint8_t r = count; r-- > 0;) {
                    if (out[r].report_id == reportId) {
                        out[r].leds = true;
                        break;
                    }
                }
            }
            usageMin = 0;
            break;
        case 0xB0:                                  /* Feature */
            usageMin = 0;
            break;
        case 0x08:                                  /* Usage */
            if (depth == 0) {
                usage = (uint8_t)value;
                if (size == 4) {
                    page = (uint16_t)(value >> 16);
                }
            }
            break;
        case 0xA0:                                  /* Collection */
            if (depth == 0) {
                inKeyboard = page == 0x01 && usage == 0x06;
                if (count < capacity) {
                    out[count].report_id = 0;
                    out[count].usage = usage;
                    out[count].usage_page = page;
                    out[count].leds = false;
                    count++;
                }
            }
            depth++;
            usageMin = 0;
            break;
        case 0xC0:                                  /* End Collection */
            if (depth) {
                depth--;
                if (depth == 0) {
                    inKeyboard = false;
                }
            }
            break;
        case 0x84:                                  /* Report ID */
            if ((uint8_t)value != reportId) {
                reportId = (uint8_t)value;
                bit = 0;
            }
            if (depth && count) {
                ReportInfo &r = out[count - 1];
                if (r.report_id == 0) {
                    r.report_id = (uint8_t)value;
                } else if (count < capacity) {      /* another report in the same collection */
                    out[count] = r;
                    out[count].report_id = (uint8_t)value;
                    out[count].leds = false;
                    count++;
                }
            }
            break;
        }
        at = (uint16_t)(at + 1 + size);
    }
    return count;
}

void in_done(void *user, uint8_t result, uint16_t length);

void arm_in(HidItf &h)
{
    if (h.mounted && !h.inBusy) {
        const uint16_t n = h.mpsIn < sizeof h.in ? h.mpsIn : sizeof h.in;
        h.inBusy = ch32rv_usb_host_xfer(h.daddr, h.epIn, h.in, n, in_done, &h);
    }
}

void in_done(void *user, uint8_t result, uint16_t length)
{
    HidItf &h = *(HidItf *)user;
    h.inBusy = false;
    if (!h.mounted) {
        return;
    }
    if (result == CH32RV_USBH_OK && length) {
        const uint8_t next = (uint8_t)((q_head + 1) % QUEUE);
        if (next == q_tail) {
            h.held = (uint16_t)(length < sizeof h.in ? length : sizeof h.in);
            return;                                 /* hid_deliver() queues it and re-arms */
        }
        Queued &q = queue[q_head];
        q.idx = (uint8_t)(&h - hids);
        q.length = (uint16_t)(length < sizeof q.data ? length : sizeof q.data);
        memcpy(q.data, h.in, q.length);
        q_head = next;
    }
    arm_in(h);
}

void out_done(void *user, uint8_t result, uint16_t length)
{
    (void)result;
    (void)length;
    ((HidItf *)user)->outBusy = false;
}

/* An interface of class HID: its interrupt endpoints. The report descriptor
 * waits for the configuration. */
uint16_t hid_open(uint8_t daddr, const uint8_t *itf, uint16_t length)
{
    if (itf[5] != 3) {
        return 0;
    }
    HidItf *h = nullptr;
    for (HidItf &x : hids) {
        if (!x.mounted && !x.daddr) {
            h = &x;
            break;
        }
    }
    if (!h) {
        return 0;
    }
    uint8_t epIn = 0, epOut = 0;
    uint16_t mpsIn = 0, descriptorLength = 0;
    const uint8_t *eps[2] = {};
    uint16_t at = itf[0];
    while (at + 2 <= length && itf[at] >= 2 && itf[at + 1] != 4 && itf[at + 1] != 11) {
        const uint8_t *d = itf + at;
        if (d[1] == 0x21 && d[0] >= 9) {
            descriptorLength = (uint16_t)(d[7] | d[8] << 8);
        } else if (d[1] == 5 && d[0] >= 7 && (d[3] & 3) == 3) {
            if ((d[2] & 0x80) && !epIn) {
                epIn = d[2];
                mpsIn = (uint16_t)((d[4] | d[5] << 8) & 0x7FF);
                eps[0] = d;
            } else if (!(d[2] & 0x80) && !epOut) {
                epOut = d[2];
                eps[1] = d;
            }
        }
        at = (uint16_t)(at + d[0]);
    }
    if (!epIn || !ch32rv_usb_host_ep_open(daddr, eps[0])) {
        return 0;
    }
    if (epOut && !ch32rv_usb_host_ep_open(daddr, eps[1])) {
        epOut = 0;
    }
    memset(h, 0, sizeof *h);
    h->daddr = daddr;
    h->itf = itf[2];
    h->subclass = itf[6];
    h->protocol = itf[7];
    h->epIn = epIn;
    h->epOut = epOut;
    h->mpsIn = mpsIn;
    h->descriptorLength = descriptorLength;
    return at;
}

/* Report protocol, as a host OS runs it: the report descriptor then says
 * what arrives, report IDs included (HID 1.11 7.2.6). */
void hid_configured(uint8_t daddr, uint8_t itf)
{
    const int idx = [&] {
        for (int i = 0; i < HID_INTERFACES; i++) {
            if (!hids[i].mounted && hids[i].daddr == daddr && hids[i].itf == itf) {
                return i;
            }
        }
        return -1;
    }();
    if (idx < 0) {
        return;
    }
    HidItf &h = hids[idx];
    ch32rv_usb_host_control_sync(daddr, 0x21, HID_REQ_SET_IDLE, 0, itf, nullptr, 0, nullptr, 1000);   /* may STALL */
    if (h.subclass == 1) {
        ch32rv_usb_host_control_sync(daddr, 0x21, HID_REQ_SET_PROTOCOL, 1, itf, nullptr, 0, nullptr, 1000);
    }
    uint8_t *desc = ch32rv_usb_host_scratch;
    uint16_t len = h.descriptorLength < CH32RV_USB_HOST_SCRATCH ? h.descriptorLength : CH32RV_USB_HOST_SCRATCH;
    uint16_t got = 0;
    if (!len || ch32rv_usb_host_control_sync(daddr, 0x81, 6, 0x2200, itf, desc, len, &got, 1000) != CH32RV_USBH_OK) {
        got = 0;
    }
    h.reportCount = parse_reports(h.reports, CH32RV_USB_HOST_HID_REPORTS, desc, got, h.kbd);
    if (h.kbd.kind == 0) {
        h.kbd.reportId = 0;      /* only a modifier field: not a layout to read keys by */
        h.kbd.modBit = 0xFFFF;
    }
    memset(h.lastKeyMap, 0, sizeof h.lastKeyMap);
    ch32rvUsbHostParseMouseReportLayout(desc, got, h.mouse);
    if (ch32rv_usb_host_hid_fields_parse) {
        for (uint8_t r = 0; r < h.reportCount; r++) {
            if (h.reports[r].usage_page == HID_PAGE_DESKTOP &&
                (h.reports[r].usage == HID_USAGE_GAMEPAD || h.reports[r].usage == HID_USAGE_JOYSTICK)) {
                ch32rv_usb_host_hid_fields_parse((uint8_t)idx, desc, got);
                break;
            }
        }
    }
    if (!ch32rv_usb_host_connected(daddr)) {
        return;
    }
    h.mounted = true;
    ch32rv_usb_host_mark_claimed(daddr, h.itf);
    h.descriptorPending = descriptor_cb_set && got;   /* read again for the sketch */
    arm_in(h);
}

/* The report descriptor is read again here: the copy the stack parsed lives
 * in the shared scratch buffer, which is not kept. */
size_t deliver_descriptor(HidItf &h)
{
    h.descriptorPending = false;
    const uint16_t len = h.descriptorLength < CH32RV_USB_HOST_SCRATCH ? h.descriptorLength : CH32RV_USB_HOST_SCRATCH;
    uint16_t got = 0;
    if (!descriptor_cb_set || !len ||
        ch32rv_usb_host_control_sync(h.daddr, 0x81, 6, 0x2200, h.itf, ch32rv_usb_host_scratch, len, &got, 1000) !=
            CH32RV_USBH_OK ||
        !got || !h.mounted) {
        return 0;
    }
    CH32RVUsbHostHIDReportDescriptor d;
    d.address = h.daddr;
    d.interfaceNumber = h.itf;
    d.data = ch32rv_usb_host_scratch;
    d.length = got;
    descriptor_cb(d);
    return 1;
}

size_t hid_deliver(CH32RVUsbHost &host)
{
    (void)host;
    size_t ran = 0;
    for (HidItf &h : hids) {
        if (h.mounted && h.descriptorPending) {
            ran += deliver_descriptor(h);
        }
    }
    /* Only what is queued now: reports that arrive during the callbacks wait
     * for the next delivery. */
    for (uint8_t n = (uint8_t)((q_head + QUEUE - q_tail) % QUEUE); n && q_tail != q_head; n--) {
        Queued q = queue[q_tail];
        q_tail = (uint8_t)((q_tail + 1) % QUEUE);
        if (q.idx < HID_INTERFACES && hids[q.idx].mounted) {
            report(hids[q.idx].daddr, q.idx, q.data, q.length);
            ran++;
        }
    }
    /* Room again: the held reports join the queue and their endpoints re-arm. */
    for (HidItf &h : hids) {
        const uint8_t next = (uint8_t)((q_head + 1) % QUEUE);
        if (!h.held || next == q_tail) {
            continue;
        }
        if (h.mounted) {
            Queued &q = queue[q_head];
            q.idx = (uint8_t)(&h - hids);
            q.length = h.held;
            memcpy(q.data, h.in, q.length);
            q_head = next;
        }
        h.held = 0;
        arm_in(h);
    }
    return ran;
}

void hid_detach(uint8_t daddr)
{
    for (HidItf &h : hids) {
        if (h.daddr == daddr) {
            if (ch32rv_usb_host_hid_fields_drop) {
                ch32rv_usb_host_hid_fields_drop((uint8_t)(&h - hids));
            }
            memset(&h, 0, sizeof h);
        }
    }
}

}  // namespace

/* ------------------------------------------------------------- the API */
/* An event's one slot, and what the listeners' file (CH32RVUsbHostListeners.cpp)
 * needs of it: _take() puts its fan-out there (returning the on*() callback
 * that was there), after which on*() hands its callback to _primary. Neither
 * is reached until a listener is added, so the slot's flag still folds. */
#define CH32RV_HOST_SLOT(name, Type, cb, set)                                                          \
    void (*ch32rv_usb_host_##name##_primary)(const CH32RVUsbHost::Type &c);                            \
    CH32RVUsbHost::Type ch32rv_usb_host_##name##_take(const CH32RVUsbHost::Type &fanout)               \
    {                                                                                                  \
        const CH32RVUsbHost::Type had = cb;                                                            \
        cb = fanout;                                                                                   \
        set = true;                                                                                    \
        return had;                                                                                    \
    }                                                                                                  \
    static void ch32rv_usb_host_##name##_set(const CH32RVUsbHost::Type &c)                             \
    {                                                                                                  \
        if (ch32rv_usb_host_##name##_primary) {                                                        \
            ch32rv_usb_host_##name##_primary(c);                                                       \
            return;                                                                                    \
        }                                                                                              \
        cb = c;                                                                                        \
        set = static_cast<bool>(c);                                                                    \
    }
CH32RV_HOST_SLOT(keyboard, KeyboardCallback, keyboard_cb, keyboard_cb_set)
CH32RV_HOST_SLOT(keyboard_state, KeyboardStateCallback, keyboard_state_cb, keyboard_state_cb_set)
CH32RV_HOST_SLOT(mouse, MouseCallback, mouse_cb, mouse_cb_set)
CH32RV_HOST_SLOT(consumer, ConsumerControlCallback, consumer_cb, consumer_cb_set)
CH32RV_HOST_SLOT(system, SystemControlCallback, system_cb, system_cb_set)
CH32RV_HOST_SLOT(gamepad, GamepadCallback, gamepad_cb, gamepad_cb_set)
void CH32RVUsbHost::onKeyboard(KeyboardCallback cb) { ch32rv_usb_host_keyboard_set(cb); }
void CH32RVUsbHost::onKeyboardState(KeyboardStateCallback cb) { ch32rv_usb_host_keyboard_state_set(cb); }

bool CH32RVUsbHost::keyboardUsesBitmapReport(uint8_t address) const
{
    for (int i = 0; i < HID_INTERFACES; i++) {
        if (hids[i].mounted && hids[i].kbd.kind == KBD_BITMAP &&
            (address == CH32RV_USB_HOST_ANY_ADDRESS || hids[i].daddr == address)) {
            return true;
        }
    }
    return false;
}
void CH32RVUsbHost::onMouse(MouseCallback cb) { ch32rv_usb_host_mouse_set(cb); }
void CH32RVUsbHost::onConsumerControl(ConsumerControlCallback cb) { ch32rv_usb_host_consumer_set(cb); }
void CH32RVUsbHost::onSystemControl(SystemControlCallback cb) { ch32rv_usb_host_system_set(cb); }
void CH32RVUsbHost::onGamepad(GamepadCallback cb)
{
    ch32rv_usb_host_hid_fields_enable();
    ch32rv_usb_host_gamepad_set(cb);
}
void CH32RVUsbHost::onHIDVendorInput(HIDVendorInputCallback cb) { vendor_cb = cb; vendor_cb_set = static_cast<bool>(cb); }
void CH32RVUsbHost::onHIDInput(HIDInputCallback cb) { input_cb = cb; input_cb_set = static_cast<bool>(cb); }
void CH32RVUsbHost::onHIDReportDescriptor(HIDReportDescriptorCallback cb) { descriptor_cb = cb; descriptor_cb_set = static_cast<bool>(cb); }
void CH32RVUsbHost::setKeyboardLayout(const CH32RVUsbHostKeyboardLayout &l) { layout = &l; }

bool CH32RVUsbHost::hidReady(uint8_t address) const
{
    for (int i = 0; i < HID_INTERFACES; i++) {
        if (hids[i].mounted && (address == CH32RV_USB_HOST_ANY_ADDRESS || hids[i].daddr == address)) {
            return true;
        }
    }
    return false;
}

bool CH32RVUsbHost::sendSetProtocol(uint8_t interfaceNumber, uint8_t address, bool bootProtocol)
{
    const uint8_t daddr = address == CH32RV_USB_HOST_ANY_ADDRESS ? resolve(address) : address;
    /* SET_PROTOCOL: class, interface; wValue 0 boot, 1 report. */
    return ch32rv_usb_host_control(*this, daddr, 0x21, HID_REQ_SET_PROTOCOL, bootProtocol ? 0 : 1, interfaceNumber,
                                   nullptr, 0, nullptr, 1000);
}

bool CH32RVUsbHost::sendHIDReport(uint8_t interfaceNumber, uint8_t reportType, uint8_t reportId,
                                  const uint8_t *data, size_t length, uint8_t address)
{
    int idx = find_index(address == CH32RV_USB_HOST_ANY_ADDRESS ? 0 : address, interfaceNumber);
    if (address == CH32RV_USB_HOST_ANY_ADDRESS) {
        for (int i = 0; i < HID_INTERFACES && idx < 0; i++) {
            if (hids[i].mounted && hids[i].itf == interfaceNumber) {
                idx = i;
            }
        }
    }
    if (idx < 0) {
        return fail(CH32RVUsbHostError::NotSupported);
    }
    if (length > HID_REPORT_MAX - 1 || (length && !data)) {
        return fail(CH32RVUsbHostError::InvalidArgument);
    }
    /* SET_REPORT over EP0, the report ID in front when there is one. */
    uint8_t buf[HID_REPORT_MAX];
    size_t n = 0;
    if (reportId) {
        buf[n++] = reportId;
    }
    memcpy(buf + n, data, length);
    n += length;
    return ch32rv_usb_host_control(*this, hids[idx].daddr, 0x21, HID_REQ_SET_REPORT,
                                   (uint16_t)((reportType << 8) | reportId), hids[idx].itf, buf, (uint16_t)n,
                                   nullptr, 1000);
}

bool CH32RVUsbHost::getHIDReport(uint8_t interfaceNumber, uint8_t reportType, uint8_t reportId, uint8_t *data,
                                 size_t length, size_t *actualLength, uint8_t address)
{
    int idx = -1;
    for (int i = 0; i < HID_INTERFACES && idx < 0; i++) {
        if (hids[i].mounted && hids[i].itf == interfaceNumber &&
            (address == CH32RV_USB_HOST_ANY_ADDRESS || hids[i].daddr == address)) {
            idx = i;
        }
    }
    if (idx < 0) {
        return fail(CH32RVUsbHostError::NotSupported);
    }
    return ch32rv_usb_host_control(*this, hids[idx].daddr, 0xA1, HID_REQ_GET_REPORT,
                                   (uint16_t)((reportType << 8) | reportId), hids[idx].itf, data,
                                   (uint16_t)length, actualLength, 1000);
}

bool CH32RVUsbHost::sendHIDVendorOutput(const uint8_t *data, size_t length, uint8_t address)
{
    uint8_t id = CH32RV_USB_HOST_HID_REPORT_ID_VENDOR;
    const int idx = find_by_page(address, 0xFF00, &id);
    if (idx < 0) {
        return fail(CH32RVUsbHostError::NotSupported);
    }
    /* The interrupt OUT endpoint when there is one, SET_REPORT otherwise (or
     * when it is busy). */
    HidItf &h = hids[idx];
    const size_t n = length + (id ? 1u : 0u);
    if (h.epOut && !h.outBusy && n <= sizeof h.out && (length == 0 || data)) {
        size_t k = 0;
        if (id) {
            h.out[k++] = id;
        }
        memcpy(h.out + k, data, length);
        h.outBusy = ch32rv_usb_host_xfer(h.daddr, h.epOut, h.out, (uint16_t)n, out_done, &h);
        if (h.outBusy) {
            return ok();
        }
    }
    return sendHIDReport(hids[idx].itf, CH32RV_USB_HOST_HID_REPORT_TYPE_OUTPUT, id, data, length,
                         hids[idx].daddr);
}

bool CH32RVUsbHost::sendHIDVendorFeature(const uint8_t *data, size_t length, uint8_t address)
{
    uint8_t id = CH32RV_USB_HOST_HID_REPORT_ID_VENDOR;
    const int idx = find_by_page(address, 0xFF00, &id);
    if (idx < 0) {
        return fail(CH32RVUsbHostError::NotSupported);
    }
    return sendHIDReport(hids[idx].itf, CH32RV_USB_HOST_HID_REPORT_TYPE_FEATURE, id, data, length,
                         hids[idx].daddr);
}

bool CH32RVUsbHost::setKeyboardLeds(bool numLock, bool capsLock, bool scrollLock, uint8_t address)
{
    const uint8_t leds = (uint8_t)((numLock ? CH32RV_USB_HOST_KEYBOARD_LED_NUM_LOCK : 0) |
                                   (capsLock ? CH32RV_USB_HOST_KEYBOARD_LED_CAPS_LOCK : 0) |
                                   (scrollLock ? CH32RV_USB_HOST_KEYBOARD_LED_SCROLL_LOCK : 0));
    /* The report goes to every keyboard report with an LED output (a keyboard collection without one, such as an
     * NKRO beside the boot keyboard, may STALL the SET_REPORT), and to a boot keyboard whose report descriptor
     * could not be read. The lock state is kept on every keyboard interface, LEDs or not: its keys follow it. */
    bool any = false, failed = false;
    for (int i = 0; i < HID_INTERFACES; i++) {
        HidItf &h = hids[i];
        if (!h.mounted || (address != CH32RV_USB_HOST_ANY_ADDRESS && h.daddr != address)) {
            continue;
        }
        uint8_t id = 0;
        bool keyboard = !h.reportCount && h.protocol == HID_ITF_PROTOCOL_KEYBOARD, lights = keyboard;
        for (uint8_t r = 0; r < h.reportCount && !lights; r++) {
            if (h.reports[r].usage_page == HID_PAGE_DESKTOP && h.reports[r].usage == HID_USAGE_KEYBOARD) {
                keyboard = true;
                if (h.reports[r].leds) {
                    lights = true;
                    id = h.reports[r].report_id;
                }
            }
        }
        if (!keyboard) {
            continue;
        }
        any = true;
        if (!lights || sendHIDReport(h.itf, CH32RV_USB_HOST_HID_REPORT_TYPE_OUTPUT, id, &leds, 1, h.daddr)) {
            h.leds = leds;
        } else {
            failed = true;
        }
    }
    if (failed) {
        return false;            /* sendHIDReport() set the error */
    }
    return any ? ok() : fail(CH32RVUsbHostError::NotSupported);
}

static uint8_t keyboard_leds(uint8_t address)
{
    for (int i = 0; i < HID_INTERFACES; i++) {
        if (hids[i].mounted && (address == CH32RV_USB_HOST_ANY_ADDRESS || hids[i].daddr == address) &&
            hids[i].leds) {
            return hids[i].leds;
        }
    }
    return 0;
}

bool CH32RVUsbHost::getKeyboardNumLock(uint8_t address) const
{
    return keyboard_leds(address) & CH32RV_USB_HOST_KEYBOARD_LED_NUM_LOCK;
}
bool CH32RVUsbHost::getKeyboardCapsLock(uint8_t address) const
{
    return keyboard_leds(address) & CH32RV_USB_HOST_KEYBOARD_LED_CAPS_LOCK;
}
bool CH32RVUsbHost::getKeyboardScrollLock(uint8_t address) const
{
    return keyboard_leds(address) & CH32RV_USB_HOST_KEYBOARD_LED_SCROLL_LOCK;
}

#else /* no host */

void CH32RVUsbHost::onKeyboard(KeyboardCallback) {}
void CH32RVUsbHost::onKeyboardState(KeyboardStateCallback) {}
bool CH32RVUsbHost::keyboardUsesBitmapReport(uint8_t) const { return false; }
void CH32RVUsbHost::onMouse(MouseCallback) {}
void CH32RVUsbHost::onConsumerControl(ConsumerControlCallback) {}
void CH32RVUsbHost::onSystemControl(SystemControlCallback) {}
void CH32RVUsbHost::onGamepad(GamepadCallback) {}
void CH32RVUsbHost::onHIDVendorInput(HIDVendorInputCallback) {}
void CH32RVUsbHost::onHIDInput(HIDInputCallback) {}
void CH32RVUsbHost::onHIDReportDescriptor(HIDReportDescriptorCallback) {}
void CH32RVUsbHost::setKeyboardLayout(const CH32RVUsbHostKeyboardLayout &) {}
bool CH32RVUsbHost::hidReady(uint8_t) const { return false; }
bool CH32RVUsbHost::sendSetProtocol(uint8_t, uint8_t, bool) { return fail(CH32RVUsbHostError::Unsupported); }
bool CH32RVUsbHost::sendHIDReport(uint8_t, uint8_t, uint8_t, const uint8_t *, size_t, uint8_t)
{
    return fail(CH32RVUsbHostError::Unsupported);
}
bool CH32RVUsbHost::getHIDReport(uint8_t, uint8_t, uint8_t, uint8_t *, size_t, size_t *, uint8_t)
{
    return fail(CH32RVUsbHostError::Unsupported);
}
bool CH32RVUsbHost::sendHIDVendorOutput(const uint8_t *, size_t, uint8_t) { return fail(CH32RVUsbHostError::Unsupported); }
bool CH32RVUsbHost::sendHIDVendorFeature(const uint8_t *, size_t, uint8_t) { return fail(CH32RVUsbHostError::Unsupported); }
bool CH32RVUsbHost::setKeyboardLeds(bool, bool, bool, uint8_t) { return fail(CH32RVUsbHostError::Unsupported); }
bool CH32RVUsbHost::getKeyboardNumLock(uint8_t) const { return false; }
bool CH32RVUsbHost::getKeyboardCapsLock(uint8_t) const { return false; }
bool CH32RVUsbHost::getKeyboardScrollLock(uint8_t) const { return false; }

#endif

const char *ch32rvUsbHostConsumerControlUsageName(uint16_t usage)
{
    switch (usage) {
    case 0xB5: return "NEXT_TRACK";
    case 0xB6: return "PREVIOUS_TRACK";
    case 0xB7: return "STOP";
    case 0xCD: return "PLAY_PAUSE";
    case 0xE2: return "MUTE";
    case 0xE9: return "VOLUME_UP";
    case 0xEA: return "VOLUME_DOWN";
    default: return "UNKNOWN";
    }
}
