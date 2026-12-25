/* The USBSS controller (USB 3.0 SuperSpeed; CH32H417 / H416, and CH32X315
 * device only): where it sits, its two interrupts, its clocks and its PHY.
 * Shared by the device driver (CH32RVUsbDcdUsbss.cpp) and the host driver
 * (CH32RVUsbHcdUsbss.cpp), which run one role at a time on it: the same
 * registers, HOST_MODE in USB_CONTROL telling them apart (RM chapter 27).
 *
 *   CH32RV_USBSS_BASE                  the registers (LINK from 0x00, USB from 0x70)
 *   ch32rv_usbss_irq_hook[0] / [1]     what the core's USBSS / USBSS_LINK
 *                                      handlers call; the role that opens the
 *                                      controller sets both
 *   ch32rv_usbss_clock_on()            HSE, the USBSS PLL, the bus clock and
 *                                      PIPE (and UTMI on H41x); false when the
 *                                      crystal or the PLL does not come up
 *   ch32rv_usbss_clock_ok()            all of them still there (SystemInit()
 *                                      run again by a probe takes them away;
 *                                      callers check from their task)
 *   ch32rv_usbss_clock_off()           the bus clock, PIPE and the PLL off
 *   ch32rv_usbss_phy_setup()           the PHY values of the series' EVT
 *   ch32rv_usbss_sendable()            whether a packet that may be sent again can go
 *                                      straight from this memory
 *   CH32RV_USBSS_LINK_DEEMPH           the LINK_CFG de-emphasis this core uses
 *   CH32RV_USBSS_LINK_CTRL_EXTRA       series bits of LINK_CTRL */
#pragma once

#if defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32X315)

#include <Arduino.h>

#include "internal/ch32rv_registers.h"

#ifdef __cplusplus
extern "C" {
#endif
extern void (*volatile ch32rv_usbss_irq_hook[2])(void);
#ifdef __cplusplus
}
#endif

#define CH32RV_USBSS_HOOK_USB  0
#define CH32RV_USBSS_HOOK_LINK 1

#if defined(CH32RV_SERIES_CH32X315)
#define CH32RV_USBSS_BASE 0x40038000u
#else
#define CH32RV_USBSS_BASE 0x40034000u
#endif

/* RCC: the USBSS PLL takes HSE (its reference select defaults to the
 * evaluation boards' crystal, 25 MHz on H41x, 20 MHz on X315). H41x: PLL in
 * RCC_CTLR 22 / 23, PIPE and UTMI in CFGR0 22 / 23. X315: PLL in RCC_CTLR
 * 26 / 27, PIPE in RCC_CTLR 28, no UTMI. */
#define CH32RV_USBSS_CTLR_HSEON  (1u << 16)
#define CH32RV_USBSS_CTLR_HSERDY (1u << 17)
#if defined(CH32RV_SERIES_CH32X315)
#define CH32RV_USBSS_CTLR_PLLON  (1u << 26)
#define CH32RV_USBSS_CTLR_PLLRDY (1u << 27)
#define CH32RV_USBSS_PIPE_REG    CH32RV_RCC_CTLR
#define CH32RV_USBSS_PIPE_BITS   (1u << 28)
#define CH32RV_USBSS_LINK_DEEMPH     0u                  /* 6 dB */
#define CH32RV_USBSS_LINK_CTRL_EXTRA 0x00000400u         /* LINK_U3_WKUP_EN */
#else
#define CH32RV_USBSS_CTLR_PLLON  (1u << 22)
#define CH32RV_USBSS_CTLR_PLLRDY (1u << 23)
#define CH32RV_USBSS_PIPE_REG    CH32RV_RCC_CFGR0
#define CH32RV_USBSS_PIPE_BITS   ((1u << 22) | (1u << 23))   /* PIPE, UTMI */
/* 6 dB (00), as X315's EVT. The RM allows 00 (6 dB) and 01 (3.5 dB, the
 * reset value and USB 3 Gen 1's nominal) in normal operation; the H41x EVT
 * writes the whole field (11, reserved for compliance). Measured as the
 * packets of 840 intervals of 48 x 1024 bytes IN (40 320 packets) that the
 * PC took as transaction errors (-71), one link training each, interleaved
 * (bench 6-2 behind the Realtek 0bda:0411 hubs, 2026-11-25):
 *   00 (6 dB)    0-11, median 0 of 21 trainings; enumerated in 0.53-0.59 s
 *   01 (3.5 dB)  1-453, median 54 of 21
 *   10 (none)    1-516 of 6;  11  35-732 of 6
 * The same over one training, the field switched every 8400 intervals
 * (403 200 packets): 00 0, 0, 1, 0 errors, 01 about 3600 each time. With 00
 * the rate also moves with the hour, up to 1 in 13 000 packets; packet by
 * packet, whatever the burst, the Mult, the buffer's memory or the CPU's
 * load, and without a Recovery: bits lost on the wire.
 * The IN direction only: the DUT's receiver took every OUT packet. 3.5 dB
 * was chosen on 2026-11-14 from the microphone's few packets a second (none
 * of 30 trainings showed errors there; 6 dB enumerated late twice in 10,
 * which 21 trainings now did not). */
#define CH32RV_USBSS_LINK_DEEMPH     0x00000000u
#define CH32RV_USBSS_LINK_CTRL_EXTRA 0u
#endif

static inline bool ch32rv_usbss_wait_ctlr(uint32_t bit)
{
    for (uint32_t t0 = millis(); !(CH32RV_RCC_CTLR & bit);) {
        if ((uint32_t)(millis() - t0) > 100u) {
            return false;
        }
    }
    return true;
}

static inline bool ch32rv_usbss_clock_on(void)
{
    CH32RV_RCC_CTLR |= CH32RV_USBSS_CTLR_HSEON;
    if (!ch32rv_usbss_wait_ctlr(CH32RV_USBSS_CTLR_HSERDY)) {
        return false;                                    /* no crystal */
    }
    CH32RV_RCC_CTLR |= CH32RV_USBSS_CTLR_PLLON;
    if (!ch32rv_usbss_wait_ctlr(CH32RV_USBSS_CTLR_PLLRDY)) {
        return false;
    }
    ch32rv_clock_enable(USBSS);
    CH32RV_USBSS_PIPE_REG |= CH32RV_USBSS_PIPE_BITS;
    return true;
}

static inline bool ch32rv_usbss_clock_ok(void)
{
    const uint32_t ready = CH32RV_USBSS_CTLR_HSERDY | CH32RV_USBSS_CTLR_PLLRDY;
    return (CH32RV_RCC_CTLR & ready) == ready &&
           (CH32RV_USBSS_PIPE_REG & CH32RV_USBSS_PIPE_BITS) == CH32RV_USBSS_PIPE_BITS;
}

static inline void ch32rv_usbss_clock_off(void)
{
    CH32RV_USBSS_PIPE_REG &= ~CH32RV_USBSS_PIPE_BITS;
    ch32rv_clock_disable(USBSS);
    CH32RV_RCC_CTLR &= ~CH32RV_USBSS_CTLR_PLLON;
}

/* Whether the DMA may send straight from `src`. When the far end asks for a
 * damaged packet again, the controller fetches it once more by itself, and out
 * of a memory slower than the main SRAM (H41x: the V5F's TCMs and the flash) it
 * can send the packet, and the rest of a chain, with a good CRC and the data
 * from 32 bytes back or 352 to 416 on (now and then 3 KB): corrupt, and nobody
 * notices. Both roles do it.
 * No isochronous packet is sent twice. (Bench, the memories in turn in one
 * stream over a link with errors: DTCM 54 bad of 449 000 blocks of 32 KB, shared
 * SRAM 0 of 871 000; as the host, DTCM 10 bad of 15 million packets, shared SRAM
 * 0 of 22 million.) */
static inline bool ch32rv_usbss_sendable(const void *src)
{
#if defined(CH32RV_SERIES_CH32X315)
    const uintptr_t ram = 0x20000000u;
#else
    const uintptr_t ram = 0x20100000u;
#endif
    return (uintptr_t)src - ram < 0x00100000u;
}

/* The PHY window (EVT USBSS_PHY_Cfg: 0x1F8 / 0x1FC, undocumented), and on
 * H41x a trim word at 0x5003C018. */
static inline void ch32rv_usbss_phy_cfg(uint8_t addr, uint16_t data)
{
    CH32RV_REG32(CH32RV_USBSS_BASE + 0x1F8u) = (1u << 23) | ((uint32_t)addr << 16) | data;
    CH32RV_REG32(CH32RV_USBSS_BASE + 0x1FCu) = 0x01u;
    (void)CH32RV_REG32(CH32RV_USBSS_BASE + 0x1FCu);
}

static inline void ch32rv_usbss_phy_setup(void)
{
#if defined(CH32RV_SERIES_CH32X315)
    ch32rv_usbss_phy_cfg(0x0C, 0x285D);
    ch32rv_usbss_phy_cfg(0x11, 0x0501);
    ch32rv_usbss_phy_cfg(0x10, 0xED29);
    ch32rv_usbss_phy_cfg(0x0D, 0xBAAA);
#else
    ch32rv_usbss_phy_cfg(0x03, 0x7C12);
    ch32rv_usbss_phy_cfg(0x0D, 0x79AA);
    ch32rv_usbss_phy_cfg(0x15, 0x4430);
    ch32rv_usbss_phy_cfg(0x13, 0x0010);
    ch32rv_usbss_phy_cfg(0x11, 0x0501);
    ch32rv_usbss_phy_cfg(0x0C, 0x255D);                  /* the reset value: ch32rv_usbss_phy_near() may have changed it */
    CH32RV_REG32(0x5003C018u) = 0xB0054000u;
#endif
}

/* The PHY for a link to another H41x (near), or as ch32rv_usbss_phy_setup()
 * has it. An H41x's receiver is overdriven by another's transmitter over a
 * short cable: with the EVT's values it loses the single bit after a run of
 * two or more (00[1]0 read as 0000, 11[0]1 as 1111), in the same data every
 * time, at any de-emphasis. Undocumented fields, found by measuring (bench:
 * nanoCH32H417 and CH32H417QEU6, 8-byte isochronous packets with a wrong
 * CRC, low swing, no de-emphasis, no scrambling):
 *   0x0D [15:12]  the transmitter's level: 7 (EVT) 22 of 7180, 2 or A 2,
 *                 0 and 5 no enumeration, F 32
 *   0x0C [3:2]    the transmitter: 11 (reset) 12 of 27000, 01 3, 00 130-290
 *   0x0C [5:4]    the receiver: 01 (reset) 12 of 27000, 11 0-2, 00 40,
 *                 10 20 and more
 *   0x0C [11:8]   the receiver: 8 to E alike (reset 5), 0 to 4 worse
 * Together 5 of 500000. */
static inline void ch32rv_usbss_phy_near(bool near)
{
#if defined(CH32RV_SERIES_CH32X315)
    (void)near;
#else
    ch32rv_usbss_phy_cfg(0x0D, near ? 0x29AA : 0x79AA);
    ch32rv_usbss_phy_cfg(0x0C, near ? 0x2D35 : 0x255D);
#endif
}

#endif
