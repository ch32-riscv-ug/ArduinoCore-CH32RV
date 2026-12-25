/* CH32H417 / H416 USBSS (SuperSpeed, 5 Gbit/s), device role (CH32RVUsbDcd.h).
 *
 * Register map from CH32H417RM chapter 27 and the EVT's USBSS device demo
 * (base 0x40034000): the LINK block from 0x00, USB_CONTROL / USB_STATUS at
 * 0x70 / 0x74, EP0 at 0x84-0x90, then endpoints 1-7 at 0xC0 + 0x20 (n-1), TX
 * half first and RX half 0x10 later. The bring-up sequence, the PHY values
 * (0x400341F8 / FC are an undocumented PHY window, 0x5003C018 a PHY trim) and
 * the link-state handling are the EVT's.
 *
 * What the RM does not say, and the EVT does not need because it answers in
 * its interrupt, comes from TinyUSB PR #3779 (dcd_ch32h417_usb30.c, measured
 * on silicon there; not merged as of 2026-10):
 *   - EP0's sequence numbers are software's and count over the whole data
 *     stage; a set ACT bit write-locks the EP0 control words, so every arm is
 *     "write 0, then one store".
 *   - The status stage of a control IN raises no interrupt; it is completed
 *     when the stack asks for it. A control OUT / no-data one ends in
 *     UDIF_STATUS, which may come before the stack asked.
 *   - An endpoint transfer rides one chain (up to 16 packets: DMA, packet
 *     stride, last length, then the packet count, which arms it); FC_ST must be
 *     cleared after arming or an NRDY the host already got is never followed
 *     by an ERDY. EOB_MODE=1 marks short packets as end of burst.
 *   - An OUT chain writes a whole maximum packet whatever room is left, so a
 *     receive with less room goes through a bounce buffer.
 *   - Stall clears the chain and sets HALT; EP_CLR would break the STALL TP.
 *   - U1/U2/U3 need PHY register 0x12 changed on entry and put back on the way
 *     out through Recovery, or the link drops about 45 s in.
 *
 * USB 2.0 fallback (the USBHS controller, on PB8/PB9) is not here: those pins
 * are also SWCLK/SWDIO and the debug interface cannot be switched off, so a
 * USB 2.0 host and a WCH-Link fight over them (TinyUSB measured the HS link
 * failing that way). A board that wants USB 2.0 gets the USBHS driver of its
 * own; this one is SuperSpeed only.
 *
 * The driver's own buffers are CH32RV_DMA_MEM: with CPU Core = V5F, in the
 * shared SRAM rather than the DTCM the V5F's data is in. A caller's IN data
 * that is not there goes out through the bounce buffer, see
 * ch32rv_usbss_sendable().
 *
 * CH32X315 has the same controller (USBSSD_TypeDef with the same offsets) at
 * 0x40038000, device only, with its own bring-up in its EVT: USBSS PLL and
 * PIPE in RCC_CTLR (26 / 27 / 28) from a 20 MHz HSE, no UTMI, 6 dB
 * de-emphasis, LINK_U3_WKUP_EN, another set of PHY values and no PHY trim.
 * Build only there. */
#if defined(CH32RV_SERIES_CH32H417) || defined(CH32RV_SERIES_CH32H416) || defined(CH32RV_SERIES_CH32X315)

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_usbss.h"
#include "internal/CH32RVUsbDcd.h"

#define SS_BASE CH32RV_USBSS_BASE
#define R8(o)  (*(volatile uint8_t *)(SS_BASE + (o)))
#define R16(o) (*(volatile uint16_t *)(SS_BASE + (o)))
#define R32(o) (*(volatile uint32_t *)(SS_BASE + (o)))

/* LINK */
#define LINK_CFG            R32(0x00)
#define LINK_CTRL           R32(0x04)
#define LINK_INT_CTRL       R32(0x08)
#define LINK_INT_FLAG       R32(0x0C)
#define LINK_STATUS         R32(0x10)
#define LINK_U2_INACT_TIMER R8(0x1D)
#define LINK_U1_WKUP_FILTER R8(0x28)
#define LINK_U1_WKUP_TMR    R16(0x2A)
#define LINK_U2_WKUP_FILTER R8(0x2C)
#define LINK_U3_WKUP_FILTER R8(0x30)
#define LINK_ISO_DLY        R16(0x40)
#define LINK_LPM_CR         R16(0x50)
#define LINK_LMP_PORT_CAP   R32(0x54)
#define LINK_LMP_RX_DATA0   R32(0x58)
#define LINK_LMP_TX_DATA0   R32(0x64)
#define LINK_LMP_TX_DATA1   R32(0x68)
#define LINK_LMP_TX_DATA2   R32(0x6C)
/* USB */
#define USB_CONTROL         R32(0x70)
#define USB_STATUS          R32(0x74)
#define UEP_TX_EN           R16(0x80)
#define UEP_RX_EN           R16(0x82)
#define UEP0_TX_CTRL        R32(0x84)
#define UEP0_RX_CTRL        R32(0x88)
#define UEP0_TX_DMA         R32(0x8C)
#define UEP0_RX_DMA         R32(0x90)
/* Endpoint n (1-7): TX at 0xC0 + 0x20 (n-1), RX 0x10 above. */
#define EP_TX(n)            (0xC0u + 0x20u * ((n) - 1u))
#define EP_RX(n)            (EP_TX(n) + 0x10u)
#define EP_CFG(b)           R8((b) + 0x0)
#define EP_CR(b)            R8((b) + 0x1)
#define EP_ST(b)            R8((b) + 0x3)
#define EP_TX_CHAIN_CR(b)   R8((b) + 0x4)          /* TX: [7:6] the chain in use, [5:4] the one to configure */
#define EP_CHAIN_ST(b)      R8((b) + 0x5)
#define EP_CHAIN_LEN(b)     R16((b) + 0x6)
#define EP_CHAIN_NUMP(b)    R8((b) + 0x8)          /* TX: EXP_NUMP, RX: MAX_NUMP; writing arms */
#define EP_RX_CHAIN_NUMP(b) R8((b) + 0x9)          /* RX: packets the chain received */
#define EP_DMA_OFS(b)       R16((b) + 0xA)
#define EP_DMA(b)           R32((b) + 0xC)

#define U3_LINK_RESET       0x80000000u
#define LINK_U2_ALLOW       0x00020000u
#define LINK_U1_ALLOW       0x00010000u
#define LINK_LTSSM_MODE     0x00008000u
#define LINK_TOUT_MODE      0x00200000u
#define LINK_TX_DEEMPH_MASK 0x00000300u
#define LINK_RX_EQ_EN       0x00000040u
#define LINK_PHY_RESET      0x00000008u
#define LINK_RX_TERM_EN     0x00000002u

#define LINK_HOT_RESET      0x00010000u
#define LINK_TX_UX_EXIT     0x00000200u
#define LINK_GO_RX_DET      0x00000080u
#define LINK_GO_DISABLED    0x00000010u
#define LINK_P2_MODE        0x00000002u

#define LINK_IF_STATE_CHG   0x80000000u
#define LINK_IF_RX_LMP_TOUT 0x00800000u
#define LINK_IF_TX_LMP      0x00400000u
#define LINK_IF_RX_LMP      0x00200000u
#define LINK_IF_WARM_RST    0x00002000u
#define LINK_IF_TERM_PRES   0x00000400u

#define LINK_STATE_MASK     0x00000F00u
#define LINK_STATE_U0       0x00000000u
#define LINK_STATE_U1       0x00000100u
#define LINK_STATE_U2       0x00000200u
#define LINK_STATE_U3       0x00000300u
#define LINK_STATE_DISABLE  0x00000400u
#define LINK_STATE_INACTIVE 0x00000600u
#define LINK_STATE_RECOVERY 0x00000800u
#define LINK_STATE_HOTRST   0x00000900u
#define LINK_STATE_POLLING  0x00000700u
#define LINK_RX_WARM_RST    0x00000002u

#define LINK_LPM_EN         0x0200u
#define LINK_LMP_TX_CAP_VLD 0x40000000u

#define LMP_SUBTYPE_MASK    (0xFu << 5)
#define LMP_U2_INACT_TOUT   (0x2u << 5)
#define LMP_PORT_CAP        (0x4u << 5)
#define LMP_PORT_CFG        (0x5u << 5)
#define LMP_PORT_CFG_RES    (0x6u << 5)
#define LMP_LINK_SPEED      (1u << 9)
#define LMP_NUM_HP_BUF      4u
#define LMP_UP_STREAM       (2u << 16)

#define USBSS_UIE_TRANSFER  0x00010000u
#define USBSS_UDIE_SETUP    0x00020000u
#define USBSS_UDIE_STATUS   0x00040000u
#define USBSS_SETUP_FLOW    0x00000020u
#define USBSS_FORCE_RST     0x00000004u
#define USBSS_USB_CLR_ALL   0x00000002u
#define USBSS_DMA_EN        0x00000001u
#define USBSS_EP_DIR        0x00001000u
#define USBSS_EP_ID_MASK    0x00000700u
#define USBSS_UDIF_STATUS   0x00000004u
#define USBSS_UDIF_SETUP    0x00000002u
#define USBSS_UIF_TRANSFER  0x00000001u

#define EP0_TX_ERDY         0x00800000u
#define EP0_TX_DPH          0x00200000u
#define EP0_TX_STALL        0x00400000u
#define EP0_RX_ERDY         0x00800000u
#define EP0_RX_ACK          0x00200000u
#define EP0_RX_STALL        0x00400000u
#define EP0_LEN_MASK        0x000007FFu

#define EP_CHAIN_AUTO       0x80u
#define EP_EOB_MODE         0x08u
#define EP_ERDY_AUTO        0x04u
#define EP_SEQ_AUTO         0x02u
#define EP_ISO_MODE         0x01u
#define EP_HALT             0x80u
#define EP_CLR              0x40u
#define EP_CHAIN_CLR        0x20u
#define EP_FC_ST            0x40u
#define EP_CHAIN_IF         0x40u
#define EP_TX_EOB_LPF       0x20u                  /* TX CHAIN_ST: the chain's last packet carries EOB / LPF */
#define EP_RX_ISO_PKT_ERR   0x10u                  /* RX CHAIN_ST: an isochronous DPP had a CRC32 error */

#define LINK_DEEMPH         CH32RV_USBSS_LINK_DEEMPH
#define LINK_DEEMPH_MASK    0x00000300u
#define LINK_DEEMPH_NONE    0x00000200u
#define LINK_TX_SWING_LOW   0x00000080u
#define LINK_RX_NO_SCRAMBLE 0x08000000u            /* RX_TS_CFG bit 3: the host's TS2s said Disable Scrambling */
#define LINK_CTRL_EXTRA     CH32RV_USBSS_LINK_CTRL_EXTRA

#define EP0_SIZE   512u
#define CHAIN_MAX  16u            /* packets per chain, and the ERDY window offered */
/* Isochronous: one transfer is one service interval and goes out (comes in)
 * as one chain, up to (Mult + 1) x (bMaxBurst + 1) = 48 packets (USB 3.2
 * 9.6.7). The controller has no Mult or burst setting of its own: the host
 * asks for the interval's packets burst by burst (ACK TPs) and the chain
 * answers them until its packets run out, the last one carrying LPF (TX
 * CHAIN_ST.EOB_LPF, or a short packet with EOB_MODE 0); an OUT chain ends at
 * the host's LPF (RX CHAIN_ST, RM 27.2.4.6). The packet counts are 8 bits
 * (TX_CHAIN_EXP_NUMP / RX_CHAIN_MAX_NUMP), and the EVT's SuperSpeed camera
 * (UVC-DVP: bMaxBurst 15, Mult 2) sends up to 32 packets an interval in one
 * chain. A second chain armed from the interrupt would come after the
 * host's next burst had found none. */
#define ISO_CHAIN_MAX 48u
/* The OUT ERDY window: packets the host may send ahead, the bulk bMaxBurst + 1
 * the descriptors give. A window of 1 with a multi-packet chain stalled after
 * two packets (bench, 2026-10-21); 4 and 16 move data. */
#define RX_WINDOW  CH32RV_USB_SS_BULK_BURST

static uint8_t ep0_buf[EP0_SIZE] CH32RV_DMA_MEM __attribute__((aligned(16)));
static uint32_t iso_zero CH32RV_DMA_MEM;     /* what a filler points at; it sends none of it */

namespace {
struct Xfer {
    uint8_t *buf;
    uint32_t len, done;          /* a whole transfer: its chains follow each other from the interrupt */
    uint16_t armed;              /* bytes in the chain in flight */
    uint16_t mps;
    uint8_t *bounce;             /* when the caller's buffer cannot take the DMA */
    uint8_t bounce_packets;      /* what it holds: one, more for a bulk IN */
    bool bounced;                /* the chain in flight uses it */
    bool active, iso;
    uint8_t chain;               /* isochronous IN: the chain the transfer's packets are in */
    uint8_t fill;                /* isochronous IN: the chain of the filler */
    bool filling;                /* isochronous IN: a filler is armed */
    uint32_t asked;              /* isochronous IN: micros() when the host last asked */
    uint32_t period;             /* isochronous IN: microseconds between its requests, 0: not known */
};
}  // namespace
static Xfer xin[8], xout[8];

/* Packets the bounce buffer of a bulk IN holds. On H41x a sketch's buffers are
 * in the DTCM unless marked CH32RV_DMA_MEM, so there it is a common path. */
#ifndef BOUNCE_IN
#if defined(CH32RV_SERIES_CH32X315)
#define BOUNCE_IN 1u
#else
#define BOUNCE_IN 4u
#endif
#endif

/* EP0 */
static uint8_t ep0_setup[8];
static uint8_t ep0_tx_seq, ep0_rx_seq;
static uint16_t ep0_in_sent;     /* bytes of this data stage sent so far */
static uint8_t pending_addr;
static bool pending_addr_valid;
static uint32_t pending_allow, pending_deny;   /* LINK_CFG U1/U2 permission, at the status stage */
static bool status_waiting;      /* a control OUT / no-data status stage is armed */
static bool status_done;         /* UDIF_STATUS came before the stack asked for the status */

/* Link */
static bool connected;           /* dcd_connect(true) and not since disconnected */
static bool link_up;             /* Port Config exchanged: enumerating at SuperSpeed */
static bool low_power;           /* PHY reconfigured for U1/U2/U3 */
static bool suspended;           /* U3 */
static uint8_t retrain_fail;
/* The de-emphasis of the next training: the series' (CH32RV_USBSS_LINK_DEEMPH,
 * the best toward a PC behind hubs) until a training fails, then the other of
 * it and none, in turn. Another H417's host takes nothing but none over a
 * short cable (bench: 6 dB and 3.5 dB never reach Port Configuration). */
static uint32_t deemph;
/* Held at none, with the low swing and the PHY for a near H41x
 * (ch32rv_usbss_phy_near()), while the host trains without scrambling:
 * a CH32RV host does that against another H417 (CH32RVUsbHcdUsbss.cpp), whose
 * receiver takes none only and is overdriven by the full swing (bench: a
 * CH32RV host on a nanoCH32H417 lost 380-450 of a microphone's packets in a
 * second at the full swing, 13-39 at the low). */
static bool deemph_held;
static uint32_t last_state;

static volatile uint32_t release_at;   /* millis() to let a held link retrain; 0 = not held */
static volatile bool attaching;  /* terminations held off after a (re)connect, until release_at */

/* A connect starts with the far end gone for longer than a host port's
 * periodic receiver detection in U2 / U3 (100 ms, USB 3.2 7.5.9 / 7.5.10).
 * Linux suspends an idle device to U3; this controller's link survives a
 * debugger's halt and a system reset with its terminations on, and the new
 * firmware trained again within that period, so the host never saw the
 * device go: it kept the old one and enumerated the new one only after
 * a timeout and a reset of its own hub, 10 s to 30 s later (bench, 6-2,
 * 2026-11-14: 1 in 8 resets after 12 s idle). */
#define ATTACH_HOLD_MS 250u

/* ------------------------------------------------------------ helpers */
static void set_address(uint8_t a)
{
    USB_CONTROL = (USB_CONTROL & 0x00FFFFFFu) | ((uint32_t)a << 24);
}

/* The DMA address is written with every arm: the controller's address
 * registers advance as packets move (TinyUSB's CH569 / H417 notes), and a
 * configuration descriptor read once came back with its bytes from offset 96
 * on taken from 32 bytes earlier (bench, 2026-10-20). */
static void ep0_arm_in(uint16_t n)
{
    UEP0_TX_CTRL = 0;
    UEP0_TX_DMA = (uint32_t)(uintptr_t)ep0_buf;
    UEP0_TX_CTRL = EP0_TX_DPH | n | ((uint32_t)ep0_tx_seq << 16) | EP0_TX_ERDY;
    ep0_tx_seq = (uint8_t)((ep0_tx_seq + 1u) & 0x1Fu);
}

static void ep0_arm_out(void)
{
    UEP0_RX_CTRL = 0;
    UEP0_RX_DMA = (uint32_t)(uintptr_t)ep0_buf;
    UEP0_RX_CTRL = EP0_RX_ERDY | EP0_RX_ACK | ((uint32_t)ep0_rx_seq << 16);
}

/* The stack's view of a finished status stage, plus what this driver keeps
 * for that moment: the address and the U1/U2 permission. */
static void status_finished(bool keep_rx = false)
{
    if (pending_addr_valid) {
        set_address(pending_addr);
        pending_addr_valid = false;
    }
    LINK_CFG = (LINK_CFG | pending_allow) & ~pending_deny;
    pending_allow = pending_deny = 0;
    UEP0_TX_CTRL = 0;
    if (!keep_rx) {
        UEP0_RX_CTRL = 0;
    }
}

static void ep0_send_next(void)
{
    Xfer &x = xin[0];
    const uint16_t left = (uint16_t)(x.len - x.done);
    const uint16_t n = left < EP0_SIZE ? left : EP0_SIZE;
    if (n) {
        memcpy(ep0_buf, x.buf + x.done, n);
    }
    x.armed = n;
    ep0_arm_in(n);
}

static void arm_in(uint8_t ep)
{
    Xfer &x = xin[ep];
    const uint32_t b = EP_TX(ep);
    const uint32_t left = x.len - x.done;
    uint16_t npkt, last;
    uint8_t *src = x.buf + x.done;
    if (x.bounce && (((uintptr_t)src & 3u) != 0 || (!x.iso && !ch32rv_usbss_sendable(src)))) {
        /* Unaligned, or in a memory it may not be sent from: through the
         * bounce buffer, as much at a time as that holds. */
        const uint32_t room = (uint32_t)x.bounce_packets * x.mps;
        const uint32_t n = left < room ? left : room;
        npkt = n ? (uint16_t)((n + x.mps - 1u) / x.mps) : 1u;
        last = (uint16_t)(n - (uint16_t)(npkt - 1u) * x.mps);
        if (n) {
            memcpy(x.bounce, src, n);
        }
        src = x.bounce;
    } else if (left == 0) {
        npkt = 1;
        last = 0;
    } else {
        const uint16_t most = x.iso ? ISO_CHAIN_MAX : CHAIN_MAX;
        const uint32_t want = (left + x.mps - 1u) / x.mps;
        if (want > most) {
            npkt = most;
            last = x.mps;
        } else {
            npkt = (uint16_t)want;
            last = (uint16_t)(left - (uint16_t)(npkt - 1u) * x.mps);
        }
    }
    EP_DMA(b) = (uint32_t)(uintptr_t)src;
    EP_DMA_OFS(b) = x.mps;
    EP_CHAIN_LEN(b) = last;
    if (x.iso) {
        /* The interval's last packet carries LPF: a short one does so by
         * itself (EOB_MODE 0); a full one that ends the transfer gets it from
         * the chain, or a host that may take more (Mult > 0, or fewer
         * packets than wBytesPerInterval) would wait for them. CHAIN_IF
         * (write-only) is left alone. */
        const bool ends = (uint32_t)x.done + (uint32_t)(npkt - 1u) * x.mps + last >= x.len;
        const uint8_t st = (uint8_t)(EP_CHAIN_ST(b) & ~(EP_CHAIN_IF | EP_TX_EOB_LPF));
        EP_CHAIN_ST(b) = (uint8_t)(st | (ends && last == x.mps ? EP_TX_EOB_LPF : 0u));
    }
    x.chain = (uint8_t)((EP_TX_CHAIN_CR(b) >> 4) & 3u);   /* CUR_CFG: the chain this arms */
    EP_CHAIN_NUMP(b) = (uint8_t)npkt;
    EP_ST(b) = EP_FC_ST;
    x.armed = (uint16_t)((uint16_t)(npkt - 1u) * x.mps + last);
}

/* An isochronous IN endpoint is never left without a chain armed. The
 * controller takes the next of its 4 chains every service interval, armed or
 * not, and a chain with no packets armed (EXP_NUMP 0) sends packets of
 * whatever memory follows the address it last held, without LPF: the
 * address reads 256 packets on, and the endpoint keeps sending those for
 * every interval after, a new transfer, CHAIN_CLR or EP_CLR notwithstanding
 * (bench: nanoCH32H417 camera to a CH32H417 host, frames of zeros after the
 * first idle interval). So the interval with no transfer gets a zero-length
 * packet (the EVT's camera keeps an empty payload armed the same way), and a
 * transfer that comes while it is still armed takes its place - or, close to
 * the host's next request, goes in the chain behind it (filler_may_go). */
static void arm_filler(uint8_t ep)
{
    Xfer &x = xin[ep];
    const uint32_t b = EP_TX(ep);
    EP_DMA(b) = (uint32_t)(uintptr_t)&iso_zero;
    EP_DMA_OFS(b) = x.mps;
    EP_CHAIN_LEN(b) = 0;
    EP_CHAIN_ST(b) = (uint8_t)(EP_CHAIN_ST(b) & ~(EP_CHAIN_IF | EP_TX_EOB_LPF));
    x.fill = (uint8_t)((EP_TX_CHAIN_CR(b) >> 4) & 3u);
    x.filling = true;
    EP_CHAIN_NUMP(b) = 1;
    EP_ST(b) = EP_FC_ST;
}

/* Taking the filler's place is only safe while the host is not asking: a
 * request that lands between the clear and the new chain (0.6 us) is answered
 * with the transfer's length from the filler's address, a packet of zeros
 * for the samples, and a filler on its way at the clear reports its end as
 * the new chain's: the transfer counts as sent, and the next one drops it.
 * Aimed at on the bench, both come from 1 us before the request to 0.5 us
 * after it, and never outside. So the times of the host's requests are
 * followed, and near one the filler stays. */
static const uint32_t ISO_GUARD_US = 10;         /* either side; the requests were up to 7 us off their grid (bench) */
static const uint32_t ISO_BYTES_PER_US = 484;    /* 5 Gbit/s: 1024 bytes of data in 1056 on the wire */
static const uint32_t ISO_KNOWN = 8;             /* intervals without a request after which the times count no more */

/* A chain of this many bytes ended: the host asked for it that much earlier.
 * It asks on a grid of service intervals, multiples of 125 us, also when an
 * interval went by unheard (an error: its chain's rest goes out in the next
 * one). What is seen here can only be late, by a slower chain or interrupt, so
 * the earliest is right: a later one moves the grid by 1 us at the most, for
 * the two clocks' difference. */
static void iso_asked(Xfer &x, uint32_t bytes)
{
    const uint32_t at = micros() - bytes / ISO_BYTES_PER_US;
    const uint32_t gap = at - x.asked;
    if (x.period && gap < ISO_KNOWN * x.period) {
        const uint32_t grid = (gap + x.period / 2u) / x.period * x.period;
        const int32_t late = (int32_t)(gap - grid);
        if (grid && late > -(int32_t)ISO_GUARD_US) {
            x.asked += grid + (late > 0 ? 1u : (uint32_t)late);
            return;
        }
        x.period = 0;                   /* off the grid: the host started again, or the interval is a shorter one */
    } else {
        x.period = x.period || gap > 0x10000u ? 0 : (gap + 62u) / 125u * 125u;
    }
    x.asked = at;
}

static bool filler_may_go(const Xfer &x)
{
    const uint32_t since = micros() - x.asked;
    if (!x.period || since >= ISO_KNOWN * x.period) {
        return false;
    }
    const uint32_t phase = since % x.period;
    /* Past the first interval the filler should have gone at the grid's last
     * point: just after it, it may be going now. */
    return phase + ISO_GUARD_US < x.period && (since < x.period || phase > ISO_GUARD_US);
}

/* An IN endpoint's chains start over at 0 with none armed. */
static void in_clear(uint8_t ep)
{
    const uint32_t b = EP_TX(ep);
    EP_CR(b) = EP_CLR | EP_CHAIN_CLR;
    EP_CR(b) = CHAIN_MAX;
    xin[ep].filling = false;
}

/* An OUT chain takes as many whole packets as the room left holds, up to
 * CHAIN_MAX, at a stride of one packet: it writes a full maximum packet
 * whatever arrives, so less room than that (or an unaligned buffer) goes one
 * packet at a time through the bounce buffer. RX_CHAIN_NUMP then says how
 * many came (bench, 2026-10-21: 16-packet chains at bMaxBurst 15). */
static void arm_out(uint8_t ep)
{
    Xfer &x = xout[ep];
    const uint32_t b = EP_RX(ep);
    uint8_t *dst = x.buf + x.done;
    const uint32_t room = x.len - x.done;
    x.bounced = room < x.mps || ((uintptr_t)dst & 3u) != 0;
    const uint32_t most = x.iso ? ISO_CHAIN_MAX : CHAIN_MAX;
    const uint32_t fit = room / x.mps;
    const uint16_t npkt = x.bounced ? 1u : (uint16_t)(fit > most ? most : fit);
    EP_DMA(b) = (uint32_t)(uintptr_t)(x.bounced ? x.bounce : dst);
    EP_DMA_OFS(b) = x.mps;
    EP_CHAIN_NUMP(b) = (uint8_t)npkt;
    EP_ST(b) = EP_FC_ST;
}

/* ------------------------------------------------------------ bring-up */
static void controller_reset(void)
{
    USB_CONTROL |= USBSS_FORCE_RST;
    USB_STATUS = USBSS_UIF_TRANSFER;
    USB_CONTROL = USBSS_UIE_TRANSFER | USBSS_UDIE_SETUP | USBSS_UDIE_STATUS | USBSS_DMA_EN | USBSS_SETUP_FLOW;
}

/* After a hot or warm reset: endpoints, flags and the address go; the link
 * stays. A reset also takes U1/U2 permission away (USB 3.2 table 9-10). */
static void engine_reset(void)
{
    controller_reset();
    const uint32_t c = USB_CONTROL;
    USB_CONTROL = c | USBSS_USB_CLR_ALL;
    USB_CONTROL = c & ~USBSS_USB_CLR_ALL;
    UEP0_TX_CTRL = 0;
    UEP0_RX_CTRL = 0;
    UEP0_TX_DMA = (uint32_t)(uintptr_t)ep0_buf;
    UEP0_RX_DMA = (uint32_t)(uintptr_t)ep0_buf;
    ep0_tx_seq = ep0_rx_seq = 0;
    status_waiting = status_done = false;
    pending_addr_valid = false;
    pending_allow = pending_deny = 0;
    LINK_CFG &= ~(LINK_U1_ALLOW | LINK_U2_ALLOW);
    for (uint8_t ep = 0; ep < 8; ep++) {
        xin[ep].active = xout[ep].active = false;
        xin[ep].filling = false;
    }
}

static void link_start(void)
{
    deemph = LINK_DEEMPH;
    deemph_held = false;
    last_state = 0xFFFFFFFFu;
    LINK_CFG = LINK_RX_EQ_EN | deemph | LINK_PHY_RESET;
    LINK_CTRL = LINK_P2_MODE | LINK_GO_DISABLED;
    LINK_CFG = LINK_RX_EQ_EN | deemph | LINK_LTSSM_MODE | LINK_TOUT_MODE;
    LINK_LPM_CR |= LINK_LPM_EN;
    LINK_INT_CTRL = LINK_IF_TX_LMP | LINK_IF_RX_LMP | LINK_IF_RX_LMP_TOUT | LINK_IF_STATE_CHG |
                    LINK_IF_WARM_RST | LINK_IF_TERM_PRES;
    LINK_CTRL = LINK_P2_MODE | LINK_GO_DISABLED | LINK_CTRL_EXTRA;
    LINK_U1_WKUP_TMR = 120;
    LINK_U1_WKUP_FILTER = 50;
    LINK_U2_WKUP_FILTER = 0;
    LINK_U3_WKUP_FILTER = 0;
    controller_reset();
    ch32rv_usbss_phy_setup();
    UEP_TX_EN = 0;
    UEP_RX_EN = 0;
    engine_reset();
    link_up = low_power = suspended = false;
    retrain_fail = 0;
    attaching = true;
    release_at = (millis() + ATTACH_HOLD_MS) | 1u;   /* dcd_poll() lets it go */
}

static void link_stop(void)
{
    USB_CONTROL = USBSS_FORCE_RST;
    LINK_CFG |= LINK_PHY_RESET | U3_LINK_RESET;
    delayMicroseconds(100);
    USB_CONTROL &= ~USBSS_FORCE_RST;
    LINK_CFG &= ~(LINK_PHY_RESET | U3_LINK_RESET);
}

/* ------------------------------------------------------------ table */
static void usb_isr(void);
static void link_isr(void);

static bool dcd_open(void)
{
    if (ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_USB] && ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_USB] != usb_isr) {
        return false;                                    /* the host has the controller */
    }
    if (!ch32rv_usbss_clock_on()) {
        return false;
    }
    ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_USB] = usb_isr;
    ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_LINK] = link_isr;
    memset(xin, 0, sizeof xin);
    memset(xout, 0, sizeof xout);
    xin[0].mps = xout[0].mps = EP0_SIZE;
    link_stop();
    return true;
}

static void dcd_connect(bool on)
{
    connected = on;
    if (on) {
        link_start();
        ch32rv_irq_enable(CH32RV_IRQN_USBSS);
        ch32rv_irq_enable(CH32RV_IRQN_USBSS_LINK);
    } else {
        ch32rv_irq_disable(CH32RV_IRQN_USBSS_LINK);
        ch32rv_irq_disable(CH32RV_IRQN_USBSS);
        link_stop();                                     /* terminations off: the host sees it go */
        link_up = false;
        attaching = false;
        release_at = 0;
    }
}

static void dcd_close(void)
{
    dcd_connect(false);
    for (uint8_t ep = 1; ep < 8; ep++) {
        free(xin[ep].bounce);
        free(xout[ep].bounce);
        xin[ep].bounce = xout[ep].bounce = nullptr;
    }
    ch32rv_usbss_clock_off();
    if (ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_USB] == usb_isr) {
        ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_USB] = nullptr;
        ch32rv_usbss_irq_hook[CH32RV_USBSS_HOOK_LINK] = nullptr;
    }
}

static CH32RVUsbSpeed dcd_speed(void)
{
    return CH32RVUsbSpeed::Super;
}

static void dcd_set_address(uint8_t address)
{
    /* Applied at the status stage already (status_finished); the stack's call
     * comes after it and writes the same value. */
    set_address(address);
}

static bool dcd_ep_open(uint8_t address, uint8_t type, uint16_t mps)
{
    const uint8_t ep = address & 0x0F;
    const bool in = address & 0x80;
    if (ep == 0 || ep > 7 || mps == 0 || mps > 1024) {
        return false;
    }
    Xfer &x = in ? xin[ep] : xout[ep];
    const uint8_t packets = in && type == CH32RV_USB_XFER_BULK ? BOUNCE_IN : 1u;
    if (!x.bounce || (uint32_t)x.bounce_packets * x.mps < (uint32_t)packets * mps) {
        free(x.bounce);
        x.bounce = (uint8_t *)malloc((size_t)packets * mps);
        if (!x.bounce) {
            return false;
        }
    }
    x.bounce_packets = packets;
    x.mps = mps;
    x.active = false;
    x.iso = type == CH32RV_USB_XFER_ISOCHRONOUS;
    if (in) {
        const uint32_t b = EP_TX(ep);
        /* Isochronous: no ERDY (the RM advises clearing ERDY_AUTO there) and
         * the EVT's EOB_MODE 0, so a short packet carries LPF. With both as
         * bulk has them, 1 in 300 microphone packets reached the host as a
         * transaction error with its samples gone; about a fifth of that
         * since (bench, 6-2, 2026-11-14). */
        EP_CFG(b) = x.iso ? (EP_CHAIN_AUTO | EP_SEQ_AUTO | EP_ISO_MODE)
                          : (EP_CHAIN_AUTO | EP_ERDY_AUTO | EP_SEQ_AUTO | EP_EOB_MODE);
        in_clear(ep);
        if (x.iso) {
            x.period = 0;
            arm_filler(ep);
        }
        UEP_TX_EN |= (uint16_t)(1u << ep);
    } else {
        const uint32_t b = EP_RX(ep);
        EP_CFG(b) = EP_CHAIN_AUTO | EP_ERDY_AUTO | EP_SEQ_AUTO | (x.iso ? EP_ISO_MODE : 0);
        EP_CR(b) = EP_CLR | EP_CHAIN_CLR;
        EP_CR(b) = RX_WINDOW;
        UEP_RX_EN |= (uint16_t)(1u << ep);
    }
    return true;
}

static void dcd_ep_close(uint8_t address)
{
    const uint8_t ep = address & 0x0F;
    if (ep == 0 || ep > 7) {
        return;
    }
    noInterrupts();
    if (address & 0x80) {
        EP_CR(EP_TX(ep)) = EP_CLR | EP_CHAIN_CLR;
        UEP_TX_EN &= (uint16_t)~(1u << ep);
        xin[ep].active = false;
        xin[ep].filling = false;
    } else {
        EP_CR(EP_RX(ep)) = EP_CLR | EP_CHAIN_CLR;
        UEP_RX_EN &= (uint16_t)~(1u << ep);
        xout[ep].active = false;
    }
    interrupts();
}

static void dcd_ep_close_all(void)
{
    noInterrupts();
    for (uint8_t ep = 1; ep < 8; ep++) {
        EP_CR(EP_TX(ep)) = EP_CLR | EP_CHAIN_CLR;
        EP_CR(EP_RX(ep)) = EP_CLR | EP_CHAIN_CLR;
        xin[ep].active = xout[ep].active = false;
        xin[ep].filling = false;
    }
    UEP_TX_EN = 0;
    UEP_RX_EN = 0;
    interrupts();
}

/* EP0, as the stack drives it: the data stage in one or more calls, then the
 * status stage as a zero-length transfer the other way. */
static void ep0_xfer(bool in, uint8_t *buffer, uint16_t length)
{
    const bool setup_in = (ep0_setup[0] & 0x80) != 0;
    if (length == 0 && in != setup_in) {
        /* The status stage. */
        if (in) {
            /* Control OUT / no data: the device answers the host's status. */
            if (status_done) {
                status_done = false;
                status_finished();
                ch32rv_usbd_isr_xfer(0x80, 0);
            } else {
                status_waiting = true;
                ep0_arm_in(0);
                ep0_arm_out();
            }
        } else {
            /* Control IN: the status OUT was armed when the data stage
             * ended (ep0_in_isr), and the stack can get here before the host
             * sends it - clearing RX_CTRL now took the armed status away, the
             * host's status DP got an NRDY no ERDY followed and the request
             * timed out (Linux 'error -110' / 'unable to get BOS descriptor',
             * H417 2026-11-14, about half the enumerations). ep0_out_isr
             * clears it once the ZLP is in. */
            status_done = false;
            status_finished(true);
            ch32rv_usbd_isr_xfer(0x00, 0);
        }
        return;
    }
    Xfer &x = in ? xin[0] : xout[0];
    x.buf = buffer;
    x.len = length;
    x.done = 0;
    x.active = true;
    if (in) {
        ep0_send_next();
    } else {
        ep0_arm_out();
    }
}

static bool dcd_xfer(uint8_t address, uint8_t *buffer, uint32_t length)
{
    const uint8_t ep = address & 0x0F;
    if (ep > 7) {
        return false;
    }
    noInterrupts();
    if (ep == 0) {
        ep0_xfer((address & 0x80) != 0, buffer, length);
    } else {
        Xfer &x = (address & 0x80) ? xin[ep] : xout[ep];
        x.buf = buffer;
        x.len = length;
        x.done = 0;
        x.active = true;
        const bool in = address & 0x80;
        if (EP_CR(in ? EP_TX(ep) : EP_RX(ep)) & EP_HALT) {
            interrupts();
            return true;                     /* dcd_stall() arms it when it clears the halt */
        }
        if (in) {
            if (x.iso && x.filling && (EP_ST(EP_TX(ep)) & (1u << x.fill)) && filler_may_go(x)) {
                in_clear(ep);                /* the filler has not gone: the transfer takes its place */
            }
            arm_in(ep);
        } else {
            arm_out(ep);
        }
    }
    interrupts();
    return true;
}

static void dcd_abort(uint8_t address)
{
    const uint8_t ep = address & 0x0F;
    if (ep == 0 || ep > 7) {
        return;
    }
    noInterrupts();
    if (address & 0x80) {
        xin[ep].active = false;
        if (xin[ep].iso) {
            in_clear(ep);
            arm_filler(ep);
        } else {
            EP_CR(EP_TX(ep)) = (uint8_t)((EP_CR(EP_TX(ep)) & EP_HALT) | EP_CHAIN_CLR | CHAIN_MAX);
        }
    } else {
        xout[ep].active = false;
        EP_CR(EP_RX(ep)) = (uint8_t)((EP_CR(EP_RX(ep)) & EP_HALT) | EP_CHAIN_CLR | RX_WINDOW);
    }
    interrupts();
}

static void dcd_stall(uint8_t address, bool on)
{
    const uint8_t ep = address & 0x0F;
    if (ep == 0 || ep > 7) {
        return;
    }
    const bool in = address & 0x80;
    const uint32_t b = in ? EP_TX(ep) : EP_RX(ep);
    const uint8_t nump = in ? CHAIN_MAX : RX_WINDOW;
    Xfer &x = in ? xin[ep] : xout[ep];
    noInterrupts();
    if (on) {
        EP_CR(b) = (uint8_t)(EP_CHAIN_CLR | nump);
        EP_CR(b) = (uint8_t)(EP_HALT | nump);
    } else {
        /* CLEAR_FEATURE(HALT): the sequence starts over; a transfer that was
         * waiting resumes from the start of the chain the clear dropped. */
        EP_CR(b) = EP_CLR | EP_CHAIN_CLR;
        EP_CR(b) = nump;
        x.filling = false;
        if (x.active) {
            if (in) {
                arm_in(ep);
            } else {
                arm_out(ep);
            }
        } else if (in && x.iso) {
            arm_filler(ep);
        }
    }
    interrupts();
}

static void dcd_ep0_stall(void)
{
    noInterrupts();
    UEP0_TX_CTRL = 0;
    UEP0_RX_CTRL = 0;
    UEP0_TX_CTRL = EP0_TX_STALL;
    UEP0_RX_CTRL = EP0_RX_ERDY | EP0_RX_STALL;
    xin[0].active = xout[0].active = false;
    status_waiting = false;
    interrupts();
}

/* Function wake would be a Device Notification TP; asking the link to leave
 * U3 is what the controller offers. */
static void dcd_remote_wakeup(void)
{
    LINK_CTRL |= LINK_TX_UX_EXIT;
}


/* SystemInit() runs again when a debug probe has rewritten RCC (wiring_time.c)
 * and its reset sequence turns HSE and the USBSS PLL off, and the PIPE / UTMI
 * clocks with CFGR0: the link is gone. Bring the clocks back and train again. */
static void clock_check(void)
{
    if (ch32rv_usbss_clock_ok() || !ch32rv_usbss_clock_on()) {
        return;
    }
    if (connected) {
        if (link_up) {
            ch32rv_usbd_isr_suspend();
        }
        link_start();
    }
}

/* A link that fails to train against a quiet far end loops Disabled ->
 * RxDetect -> Polling at hardware speed; after three in a row it is held in
 * Disabled for 20 ms (TinyUSB measured the storm starving the debug link). */
static void dcd_poll(void)
{
    clock_check();
    const uint32_t at = release_at;
    if (at && (int32_t)(millis() - at) >= 0) {
        release_at = 0;
        if (attaching) {
            attaching = false;
            LINK_CFG |= LINK_RX_TERM_EN;
        }
        LINK_CTRL &= ~LINK_GO_DISABLED;
    }
}

/* ------------------------------------------------------------ interrupts */
/* A training that failed before Port Configuration: the next one with the
 * other de-emphasis. */
static void deemph_next(void)
{
    if (deemph_held) {
        return;
    }
    deemph = (deemph == LINK_DEEMPH_NONE) ? LINK_DEEMPH : LINK_DEEMPH_NONE;
    LINK_CFG = (LINK_CFG & ~LINK_DEEMPH_MASK) | deemph;
}

static void link_isr(void)
{
    const uint32_t f = LINK_INT_FLAG;
    const uint32_t state = LINK_STATUS & LINK_STATE_MASK;
    if (f & LINK_IF_STATE_CHG) {
        LINK_INT_FLAG = LINK_IF_STATE_CHG;
        /* RX_TS_CFG holds the last training's TS2s (bench: still set after
         * a reset), so read only right after one. */
        if (state == LINK_STATE_U0 && last_state == LINK_STATE_POLLING) {
            const bool held = (LINK_CTRL & LINK_RX_NO_SCRAMBLE) != 0;
            if (held != deemph_held) {
                deemph_held = held;
                deemph = held ? LINK_DEEMPH_NONE : LINK_DEEMPH;
                LINK_CFG = (LINK_CFG & ~(LINK_DEEMPH_MASK | LINK_TX_SWING_LOW)) | deemph |
                           (held ? LINK_TX_SWING_LOW : 0u);
                ch32rv_usbss_phy_near(held);
                /* The host trains once more after this: its receiver keeps
                 * the gain of the training. */
            }
        }
        last_state = state;
        switch (state) {
        case LINK_STATE_DISABLE:
            if (attaching) {
                break;                                   /* held: dcd_poll() releases it */
            }
            if (retrain_fail < 0xFF) {
                retrain_fail++;
            }
            if (retrain_fail >= 3) {
                release_at = (millis() + 20u) | 1u;
            } else {
                LINK_CTRL &= ~LINK_GO_DISABLED;
            }
            /* fall through */
        case LINK_STATE_INACTIVE:
            if (!link_up && state == LINK_STATE_INACTIVE) {
                deemph_next();                           /* the host's warm reset trains again */
            }
            if (link_up) {
                link_up = false;
                suspended = low_power = false;
                ch32rv_usbd_isr_suspend();               /* gone: as good as suspended until a reset */
            }
            break;
        case LINK_STATE_HOTRST:
            engine_reset();
            suspended = low_power = false;
            ch32rv_usbd_isr_reset();
            LINK_CTRL &= ~LINK_HOT_RESET;
            break;
        case LINK_STATE_U3:
            suspended = true;
            ch32rv_usbd_isr_suspend();
            /* fall through */
        case LINK_STATE_U1:
        case LINK_STATE_U2:
            low_power = true;
            ch32rv_usbss_phy_cfg(0x12, (uint16_t)(0x67C8u & ~(1u << 9)));
            break;
        case LINK_STATE_RECOVERY:
            if (low_power) {
                low_power = false;
                delayMicroseconds(100);
                ch32rv_usbss_phy_cfg(0x12, 0x67C8);
            }
            if (suspended) {
                suspended = false;
                ch32rv_usbd_isr_resume();
            }
            break;
        default:
            break;
        }
    } else if (f & LINK_IF_TERM_PRES) {
        LINK_INT_FLAG = LINK_IF_TERM_PRES;
    } else if (f & LINK_IF_RX_LMP_TOUT) {
        LINK_INT_FLAG = LINK_IF_RX_LMP_TOUT;
        LINK_CTRL |= LINK_GO_DISABLED;
        LINK_CTRL |= LINK_GO_RX_DET;
    } else if (f & LINK_IF_TX_LMP) {
        LINK_INT_FLAG = LINK_IF_TX_LMP;
        LINK_LMP_TX_DATA0 = LMP_LINK_SPEED | LMP_PORT_CAP;
        LINK_LMP_TX_DATA1 = LMP_UP_STREAM | LMP_NUM_HP_BUF;
        LINK_LMP_TX_DATA2 = 0;
    } else if (f & LINK_IF_RX_LMP) {
        LINK_INT_FLAG = LINK_IF_RX_LMP;
        const uint32_t rx0 = LINK_LMP_RX_DATA0;
        if ((rx0 & LMP_SUBTYPE_MASK) == LMP_PORT_CFG) {
            /* Port Configuration: answer it, and the link is ours. */
            LINK_LMP_TX_DATA0 = LMP_LINK_SPEED | LMP_PORT_CFG_RES;
            LINK_LMP_TX_DATA1 = 0;
            LINK_LMP_TX_DATA2 = 0;
            LINK_LMP_PORT_CAP |= LINK_LMP_TX_CAP_VLD;
            retrain_fail = 0;
            link_up = true;
            ch32rv_usbd_isr_reset();
        } else if ((rx0 & LMP_SUBTYPE_MASK) == LMP_U2_INACT_TOUT) {
            LINK_U2_INACT_TIMER = (uint8_t)(rx0 >> 9);
        }
    } else if (f & LINK_IF_WARM_RST) {
        LINK_INT_FLAG = LINK_IF_WARM_RST;
        if (LINK_STATUS & LINK_RX_WARM_RST) {
            engine_reset();
            suspended = low_power = false;
            LINK_CTRL |= LINK_GO_DISABLED;
            __asm__ volatile("nop; nop; nop; nop");
            LINK_CTRL &= ~LINK_GO_DISABLED;
            ch32rv_usbd_isr_reset();
        }
    } else {
        LINK_INT_FLAG = f;
    }
}

static void setup_isr(void)
{
    memcpy(ep0_setup, ep0_buf, 8);
    ep0_tx_seq = ep0_rx_seq = 0;
    ep0_in_sent = 0;
    status_waiting = status_done = false;
    pending_addr_valid = false;
    pending_allow = pending_deny = 0;
    xin[0].active = xout[0].active = false;
    /* Requests whose effect this driver owns, applied once their status
     * stage has run (status_finished): the stack answers them generically. */
    const uint8_t type = ep0_setup[0], req = ep0_setup[1];
    const uint16_t value = (uint16_t)(ep0_setup[2] | (ep0_setup[3] << 8));
    if (type == 0x00 && req == 5) {                      /* SET_ADDRESS */
        pending_addr = (uint8_t)(value & 0x7F);
        pending_addr_valid = true;
    } else if (type == 0x00 && req == 0x31) {            /* SET_ISOCH_DELAY: ns */
        LINK_ISO_DLY = value;
    } else if (type == 0x00 && (req == 1 || req == 3) && (value == 48 || value == 49)) {
        /* U1_ENABLE / U2_ENABLE: without the ALLOW bit the link refuses LGO_Ux. */
        const uint32_t bit = value == 48 ? LINK_U1_ALLOW : LINK_U2_ALLOW;
        (req == 3 ? pending_allow : pending_deny) = bit;
    }
    ch32rv_usbd_isr_setup(ep0_setup);
}

static void ep0_in_isr(void)
{
    Xfer &x = xin[0];
    if (!x.active) {
        return;                                          /* the status ZLP: UDIF_STATUS ends it */
    }
    x.done = (uint16_t)(x.done + x.armed);
    ep0_in_sent = (uint16_t)(ep0_in_sent + x.armed);
    if (x.done < x.len) {
        ep0_send_next();
        return;
    }
    x.active = false;
    UEP0_TX_CTRL = 0;
    /* The end of the data stage - a short packet, or all the host asked for:
     * the status OUT is armed now, before the stack hears of it, or the host's
     * status DP gets an NRDY that no ERDY follows. */
    const uint16_t wlength = (uint16_t)(ep0_setup[6] | (ep0_setup[7] << 8));
    if (x.armed < EP0_SIZE || ep0_in_sent >= wlength) {
        ep0_arm_out();
    }
    ch32rv_usbd_isr_xfer(0x80, x.done);
}

static void ep0_out_isr(void)
{
    Xfer &x = xout[0];
    const uint16_t n = (uint16_t)(UEP0_RX_CTRL & EP0_LEN_MASK);
    if (!x.active) {
        /* A control IN's status ZLP: nothing to report (ep0_xfer finishes it). */
        UEP0_RX_CTRL = 0;
        return;
    }
    ep0_rx_seq = (uint8_t)((ep0_rx_seq + 1u) & 0x1Fu);
    const uint16_t room = (uint16_t)(x.len - x.done);
    const uint16_t take = n < room ? n : room;
    memcpy(x.buf + x.done, ep0_buf, take);
    x.done = (uint16_t)(x.done + take);
    if (x.done >= x.len || n < EP0_SIZE) {
        x.active = false;
        UEP0_RX_CTRL = 0;
        ch32rv_usbd_isr_xfer(0x00, x.done);
    } else {
        ep0_arm_out();
    }
}

static void ep_in_isr(uint8_t ep)
{
    Xfer &x = xin[ep];
    const uint32_t b = EP_TX(ep);
    const uint8_t no = (uint8_t)(EP_CHAIN_ST(b) & 3u);   /* CHAIN_NO: the chain that ended */
    EP_CHAIN_ST(b) = (uint8_t)(EP_CHAIN_IF | no);
    if (x.iso) {
        const bool filler = x.filling && no == x.fill;
        iso_asked(x, filler ? 0 : x.armed);
        if (filler) {
            x.filling = false;
            if (!x.active) {
                arm_filler(ep);
            }
            return;
        }
        if (!x.active || no != x.chain) {
            return;
        }
    } else if (!x.active) {
        return;
    }
    x.done += x.armed;
    if (x.done < x.len) {
        arm_in(ep);
        return;
    }
    x.active = false;
    ch32rv_usbd_isr_xfer((uint8_t)(0x80 | ep), x.done);
    if (x.iso && !x.filling) {
        arm_filler(ep);
    }
}

static void ep_out_isr(uint8_t ep)
{
    Xfer &x = xout[ep];
    const uint32_t b = EP_RX(ep);
    const uint16_t last = EP_CHAIN_LEN(b);          /* the last packet's length */
    const uint8_t got = EP_RX_CHAIN_NUMP(b);         /* packets in this chain */
    const uint8_t chain_st = EP_CHAIN_ST(b);
    EP_CHAIN_ST(b) = EP_CHAIN_IF;
    if (!x.active) {
        return;
    }
    /* Isochronous: a DPP with a bad CRC32 (RX CHAIN_ST.ISO_PKT_ERR, RM
     * 27.2.4.6) is still written to the buffer and counted. Which of the
     * chain's packets it was is not said, so the interval is dropped: no
     * retry comes for isochronous data, and a gap is better than wrong
     * samples (a CH32RV host's ramp arrived with its byte sum 0.15-0.2 %
     * high). */
    const uint32_t n = (x.iso && (chain_st & EP_RX_ISO_PKT_ERR)) ? 0u
                     : got ? (uint32_t)(got - 1u) * x.mps + last : last;
    const uint32_t room = x.len - x.done;
    const uint32_t take = n < room ? n : room;
    if (x.bounced && take) {
        memcpy(x.buf + x.done, x.bounce, take);
    }
    x.done += take;
    /* Isochronous: a chain is a service interval (it ended at the host's LPF
     * or full), and so the transfer. */
    if (x.done >= x.len || last < x.mps || x.iso) {
        x.active = false;
        ch32rv_usbd_isr_xfer(ep, x.done);
    } else {
        arm_out(ep);
    }
}

static void usb_isr(void)
{
    const uint32_t st = USB_STATUS;
    if ((st & USBSS_UDIF_SETUP) && !(st & USBSS_UDIF_STATUS)) {
        USB_STATUS = USBSS_UDIF_SETUP;
        setup_isr();
    } else if (st & USBSS_UDIF_STATUS) {
        USB_STATUS = USBSS_UDIF_STATUS;
        if (status_waiting) {
            status_waiting = false;
            status_finished();
            ch32rv_usbd_isr_xfer(0x80, 0);
        } else {
            UEP0_TX_CTRL = 0;
            UEP0_RX_CTRL = 0;
            status_done = true;                          /* before the stack asked: see ep0_xfer */
        }
    } else if (st & USBSS_UIF_TRANSFER) {
        const uint8_t ep = (uint8_t)((st & USBSS_EP_ID_MASK) >> 8);
        const bool in = (st & USBSS_EP_DIR) != 0;
        if (ep == 0) {
            if (in) {
                ep0_in_isr();
            } else {
                ep0_out_isr();
            }
        } else if (in) {
            ep_in_isr(ep);
        } else {
            ep_out_isr(ep);
        }
    }
}

const CH32RVUsbDcd ch32rv_usb_dcd_usbss = {
    "USBSS (CH32H417/H416/X315)", 8, 1024, 1u << (uint8_t)CH32RVUsbSpeed::Super,
    dcd_open, dcd_close, dcd_connect, dcd_speed, dcd_set_address,
    dcd_ep_open, dcd_ep_close, dcd_ep_close_all, dcd_xfer, dcd_abort, dcd_stall, dcd_ep0_stall, dcd_remote_wakeup,
    dcd_poll,
    0x7FFFFFFFu,   /* a whole transfer, chain after chain from the interrupt */
};

#endif
