/* CH32RVUsbHost: onGamepad()'s `fields` - a gamepad interface's input fields,
 * read from its report descriptor when it is configured and given their
 * values from each report, as EspUsbHost's (decodeHIDInputFields()). Linked
 * only by onGamepad() / addGamepadListener(), so the table costs nothing in a
 * sketch without them. */
#include "internal/CH32RVUsbHostInternal.h"

#include <string.h>

#if CH32RV_USB_HOST_STACK

namespace {

#define SLOTS 4   /* the HID interfaces (CH32RVUsbHostHid.cpp's HID_INTERFACES) */

/* Every gamepad's fields in one table, each interface's together and sorted
 * by report ID, so a report's fields are one run of it. */
CH32RVUsbHostHIDFieldValue table[CH32RV_USB_HOST_HID_FIELDS];
uint8_t used;
uint8_t first[SLOTS], count[SLOTS];

void drop(uint8_t slot)
{
    if (slot >= SLOTS || !count[slot]) {
        return;
    }
    const uint8_t at = first[slot], n = count[slot];
    memmove(&table[at], &table[at + n], (used - at - n) * sizeof table[0]);
    used = (uint8_t)(used - n);
    for (uint8_t s = 0; s < SLOTS; s++) {
        if (count[s] && first[s] > at) {
            first[s] = (uint8_t)(first[s] - n);
        }
    }
    count[slot] = 0;
}

int32_t item_signed(uint32_t v, uint8_t size)
{
    if (size == 1) {
        return (int8_t)v;
    }
    if (size == 2) {
        return (int16_t)v;
    }
    return (int32_t)v;
}

/* HID 1.11 6.2.2: the globals and locals that place an Input item's fields. */
void parse(uint8_t slot, const uint8_t *d, uint16_t length)
{
    drop(slot);
    if (slot >= SLOTS) {
        return;
    }
    first[slot] = used;
    uint16_t usagePage = 0;
    int32_t logicalMin = 0, logicalMax = 0;
    uint8_t reportSize = 0, reportCount = 0, reportId = 0;
    uint16_t usages[16];
    uint8_t usageCount = 0;
    uint16_t usageMin = 0, usageMax = 0;
    bool range = false;
    /* The bit position in each report ID's body: IDs seen so far, in order. */
    uint8_t idList[8] = {};
    uint16_t idBits[8] = {};
    uint8_t ids = 1;   /* idList[0] = ID 0 */
    for (uint16_t at = 0; at < length;) {
        const uint8_t prefix = d[at];
        if (prefix == 0xFE) {   /* long item */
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
        switch (prefix & 0xFC) {
        case 0x04: usagePage = (uint16_t)value; break;                      /* Usage Page */
        case 0x14: logicalMin = item_signed(value, size); break;           /* Logical Minimum */
        case 0x24: logicalMax = item_signed(value, size); break;           /* Logical Maximum */
        case 0x74: reportSize = (uint8_t)value; break;                      /* Report Size */
        case 0x94: reportCount = (uint8_t)value; break;                     /* Report Count */
        case 0x84:                                                          /* Report ID */
            reportId = (uint8_t)value;
            break;
        case 0x08:                                                          /* Usage */
            if (usageCount < sizeof usages / sizeof usages[0]) {
                usages[usageCount++] = (uint16_t)value;
            }
            break;
        case 0x18: usageMin = (uint16_t)value; range = true; break;         /* Usage Minimum */
        case 0x28: usageMax = (uint16_t)value; range = true; break;         /* Usage Maximum */
        case 0x80: {                                                        /* Input */
            uint8_t k = 0;
            while (k < ids && idList[k] != reportId) {
                k++;
            }
            if (k == ids && ids < sizeof idList) {
                idList[ids] = reportId;
                idBits[ids] = 0;
                ids++;
            }
            const uint8_t flags = (uint8_t)value;
            const uint8_t n = k < ids ? (reportCount ? reportCount : 1) : 0;   /* past 8 report IDs: none */
            for (uint8_t f = 0; f < n; f++) {
                if (!(flags & 1u) && reportSize && used < CH32RV_USB_HOST_HID_FIELDS) {
                    CH32RVUsbHostHIDFieldValue &v = table[used++];
                    v = CH32RVUsbHostHIDFieldValue();
                    v.reportId = reportId;
                    v.usagePage = usagePage;
                    if (f < usageCount) {
                        v.usage = usages[f];
                    } else if (range && usageMin <= usageMax) {
                        const uint16_t u = (uint16_t)(usageMin + f);
                        v.usage = u <= usageMax ? u : usageMax;
                    }
                    v.logicalMin = logicalMin;
                    v.logicalMax = logicalMax;
                    v.bitOffset = idBits[k];
                    v.bitSize = reportSize;
                    v.flags = flags;
                }
                idBits[k] = (uint16_t)(idBits[k] + reportSize);
            }
            usageCount = 0;   /* a main item ends the locals */
            range = false;
            usageMin = usageMax = 0;
            break;
        }
        case 0x90:                                                          /* Output */
        case 0xB0:                                                          /* Feature */
        case 0xA0:                                                          /* Collection */
        case 0xC0:                                                          /* End Collection */
            usageCount = 0;
            range = false;
            usageMin = usageMax = 0;
            break;
        default:
            break;
        }
        at = (uint16_t)(at + 1 + size);
    }
    count[slot] = (uint8_t)(used - first[slot]);
    /* By report ID, keeping the descriptor's order within one (insertion sort: a handful). */
    CH32RVUsbHostHIDFieldValue *t = &table[first[slot]];
    for (uint8_t i = 1; i < count[slot]; i++) {
        const CH32RVUsbHostHIDFieldValue v = t[i];
        uint8_t j = i;
        while (j && t[j - 1].reportId > v.reportId) {
            t[j] = t[j - 1];
            j--;
        }
        t[j] = v;
    }
}

uint32_t bits(const uint8_t *data, size_t length, uint16_t offset, uint8_t size)
{
    uint32_t v = 0;
    for (uint8_t i = 0; i < size && i < 32; i++) {
        const uint32_t bit = (uint32_t)offset + i;
        if (bit / 8 >= length) {
            break;
        }
        v |= (uint32_t)((data[bit / 8] >> (bit % 8)) & 1u) << i;
    }
    return v;
}

size_t decode(uint8_t slot, uint8_t reportId, const uint8_t *body, size_t length,
              const CH32RVUsbHostHIDFieldValue **fields)
{
    *fields = nullptr;
    if (slot >= SLOTS) {
        return 0;
    }
    CH32RVUsbHostHIDFieldValue *t = &table[first[slot]];
    size_t start = 0, n = 0;
    for (size_t i = 0; i < count[slot]; i++) {
        if (t[i].reportId != reportId) {
            if (n) {
                break;
            }
            start = i + 1;
            continue;
        }
        CH32RVUsbHostHIDFieldValue &v = t[i];
        const uint32_t raw = bits(body, length, v.bitOffset, v.bitSize);
        if (v.logicalMin < 0 && v.bitSize && v.bitSize < 32 && (raw & (1u << (v.bitSize - 1)))) {
            v.value = (int32_t)(raw | ~((1u << v.bitSize) - 1u));   /* sign-extended */
        } else {
            v.value = (int32_t)raw;
        }
        n++;
    }
    if (n) {
        *fields = &t[start];
    }
    return n;
}

}  // namespace

void ch32rv_usb_host_hid_fields_enable()
{
    ch32rv_usb_host_hid_fields_parse = parse;
    ch32rv_usb_host_hid_fields_decode = decode;
    ch32rv_usb_host_hid_fields_drop = drop;
}

#endif
