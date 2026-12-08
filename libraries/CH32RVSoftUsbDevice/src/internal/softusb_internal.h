/* What CH32RVSoftUsbDevice.cpp (the device: EP0, descriptors, the software interrupt) and the interfaces
 * (SerialSoftUSB.cpp ...) share with each other and with CH32RVSoftUsbDevice_v003.S (the bus). Not for sketches. */
#pragma once

#include <Arduino.h>
#include <stddef.h>
#include "softusb_config.h"
#include "../CH32RVSoftUsbDevice.h"

#define CH32RV_SU_REG32(a) (*(volatile uint32_t *)(a))
#define CH32RV_SU_STK_CNT (*(volatile uint32_t *)0xE000F008u)   /* SysTick's count (the handler's STK) */

/* A packet to send (ch32rv_su_tx): its bytes from the SYNC, 3 a word LSB first with a 1 above the last bit, then a
 * 0 word. A DATA packet's 12 bytes take 4 words, a handshake's 2 bytes 1. */
struct TxPacket { uint32_t w[5]; };
struct TxShort { uint32_t w[2]; };
static_assert(sizeof(TxPacket) == 20 && sizeof(TxPacket) == sizeof(CH32RVSoftUsbPacket), "CH32RVSoftUsbDevice_v003.S");

/* The state the assembly shares (its ST_* offsets). */
static_assert(CH32RV_SOFTUSB_IN_SLOTS >= 1 && CH32RV_SOFTUSB_IN_SLOTS <= 3, "CH32RV_SOFTUSB_IN_SLOTS: 1 to 3");
static_assert((CH32RV_SOFTUSB_OUT_SLOTS & (CH32RV_SOFTUSB_OUT_SLOTS - 1)) == 0 && CH32RV_SOFTUSB_OUT_SLOTS <= 4,
              "the OUT ring's slot is its count's low bits: 1, 2 or 4");
struct OutSlot { uint32_t raw[4]; uint16_t bits; uint8_t seq, pad; };
struct SuState {
    volatile uint8_t addr, in_rdy, stall0, sent_ep, in_done, expect, expect_ep, dpend;      // 0..7
    volatile uint8_t tog, oh, ot, in_cur, seq, dseq, nbad, trim;                           // 8..15
    volatile uint16_t rbits, dbits;                                                         // 16, 18
    volatile uint32_t lastka;                                                               // 20
    volatile uint32_t resets;                                                               // 24
    volatile uint32_t raw[4];                                                               // 28
    volatile uint32_t draw[4];                                                              // 44: a SETUP's DATA
    volatile uint32_t teop;                                                                 // 60
    /* ep_tog: bit n, EP n's next DATA is DATA1 (the task's). naddr: SET_ADDRESS's address while its status stage's
     * ACK is awaited, 0 none - a token to it means the host had the status and its ACK was lost: the handler takes it */
    volatile uint8_t nka, ep_tog, naddr, pad;                                                // 64
    volatile OutSlot ring[CH32RV_SOFTUSB_OUT_SLOTS];                                        // 68: OUT DATA, in order
    /* the pins (begin()): the GPIO port's base, INDR masks (D-'s is its EXTI line too: the line is the pin's bit),
     * BSHR words, CFGLR fields */
    uint32_t port, m_dm, m_both, b_j, cfg_in;
    /* EP1 / EP2's interrupt IN: the packet to send (TxPacket's words), put by the task once made; the host's ACK
     * clears it */
    uint32_t *volatile ep_in[2];
};
static_assert(offsetof(SuState, rbits) == 16 && offsetof(SuState, lastka) == 20 && offsetof(SuState, raw) == 28 &&
              offsetof(SuState, draw) == 44 && offsetof(SuState, teop) == 60 && offsetof(SuState, nka) == 64 &&
              offsetof(SuState, naddr) == 66 &&
              offsetof(SuState, ring) == 68 && sizeof(OutSlot) == 20 &&
              offsetof(SuState, port) == 68 + 20 * CH32RV_SOFTUSB_OUT_SLOTS &&
              offsetof(SuState, cfg_in) == offsetof(SuState, port) + 16 &&
              offsetof(SuState, ep_in) == offsetof(SuState, port) + 20,
              "CH32RVSoftUsbDevice_v003.S's offsets");

extern "C" {
extern SuState ch32rv_su_st;
extern TxPacket ch32rv_su_c_in[CH32RV_SOFTUSB_IN_SLOTS];
}

namespace ch32rv_softusb {

enum : uint8_t {
    PID_OUT = 0xE1, PID_IN = 0x69, PID_SETUP = 0x2D, PID_DATA0 = 0xC3, PID_DATA1 = 0x4B,
    PID_ACK = 0xD2, PID_NAK = 0x5A, PID_STALL = 0x1E
};

/* CRC-16/USB a byte at a time: a byte table (512 bytes of flash). */
extern const uint16_t crc_tab[256];
inline uint16_t crc_byte(uint16_t crc, uint8_t b)
{
    return (uint16_t)((crc >> 8) ^ crc_tab[(uint8_t)(crc ^ b)]);
}
uint16_t crc16(const uint8_t *p, int n);
/* A standard or vendor request to the device itself that the device does not answer (a BOS, a vendor request, a
 * string past the config's): a declared part's (CH32RVSoftUsbDeviceDfuRuntime's) hook, which answers through
 * SoftUsbDevice (reply(), replyStream(), statusIn()) and returns true, or false to STALL it. With one, the device
 * is USB 2.01. nullptr: none (its code not linked). */
extern bool (*device_request)(const uint8_t *setup);
/* A DATA (data true: its CRC after) or handshake packet's words. */
void pack(uint32_t *w, uint8_t pid, const uint8_t *d, int n, bool data);
/* An 8-byte DATA packet's 12 bytes from the SYNC as 4 full words, its CRC given. */
inline void pack_words(uint32_t *w, uint8_t pid, const uint8_t *b, uint16_t c)
{
    const uint32_t end = 1u << 24;
    w[0] = 0x80u | ((uint32_t)pid << 8) | ((uint32_t)b[0] << 16) | end;
    w[1] = b[1] | ((uint32_t)b[2] << 8) | ((uint32_t)b[3] << 16) | end;
    w[2] = b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | end;
    w[3] = b[7] | ((uint32_t)(c & 0xffu) << 8) | ((uint32_t)(c >> 8) << 16) | end;
    w[4] = 0;
}
/* The received words (the handler dropped the stuffed bits as they came) to bytes, the PID first. */
int unstuff(const uint32_t *w, int nbits, uint8_t *out, int max);

}  // namespace ch32rv_softusb
