/* CH32RVUsbPd.h - ask a USB PD source for a voltage (sink).
 *
 *     #include <CH32RVUsbPd.h>
 *
 *     if (USBPD.begin()) {
 *         while (!USBPD.ready()) { }              // charger enumerated
 *         for (uint8_t i = 0; i < USBPD.profileCount(); i++) {
 *             CH32RVUsbPdProfile p = USBPD.profile(i);     // what the charger offers
 *         }
 *         USBPD.request(9000);                    // 9 V, please
 *     }
 *     void loop() { }                             // nothing to call: begin() attached the driver
 *
 * begin() attaches the driver as a system service (ch32rv_service.h): delay()
 * and the return of loop() run attach detection, the spec's timers,
 * retransmission and the PPS keepalive, so a sketch never calls a maintain()
 * for the link to stay up. Every public call - ready(), connected(),
 * request() - also moves the driver along, so waiting on
 * ready() alone is enough to reach a contract.
 *
 * VERIFIED against real chargers (CH32X035 on a WeAct board): a
 * 5/9/12/15/20 V fixed supply and a 5/9/12 V + 3.3-11 V PPS one - attach,
 * Source_Capabilities, the driver's own 5 V contract, every fixed level and
 * back, PPS at both ends and the middle of its range held 20 s on maintain()
 * alone (before the system service; tests/instrumented/pd now holds it on the
 * service alone), refusals, and a restart under a live contract
 * (tests/bench/basic/pd_sink). Implemented for
 * CH32X035 (checked on hardware), L103/M103, V205, X305/X315 and H41x (built
 * only, usbpd_hw.h), and M030's USBPD0; begin() returns false on X033 (no
 * CC pad).
 *
 * What the driver does on its own, following USB PD R3.1:
 *
 *   - answers Source_Capabilities with a Request: for the profile the sketch
 *     last obtained if the same charger still offers that very PDO, else
 *     profile 0 (5 V); a detach forgets the choice -
 *     the spec requires a Request, so silence is not an option
 *   - starting late (a reset, a re-flash) while the charger already holds a
 *     contract: no Source_Capabilities arrive, so after tTypeCSinkWaitCap it
 *     sends Soft_Reset (VBUS stays up), then Hard Reset (VBUS drops and comes
 *     back at 5 V - a board powered only from VBUS restarts), at most twice;
 *     a charger that never answers is Type-C only: connected(), not ready()
 *   - retransmits a message the charger did not GoodCRC (twice), ignores a
 *     message the charger repeated, and follows the response timers
 *     (Accept 30 ms, PS_RDY 550 ms) with a Soft/Hard Reset
 *   - answers Get_Sink_Cap with a 5 V Sink_Capabilities, and anything it does
 *     not implement with Not_Supported (PD 3.0) or Reject (PD 2.0)
 *   - re-requests a PPS contract every 5 s (the charger drops one that goes
 *     quiet for 10 s) from the system service - delay(30000) is fine; a
 *     loop() or a callback that does not return for seconds is not
 *   - notices the charger going away when CC falls below vRd-Connect (only
 *     meaningful on a board not powered from that same VBUS)
 *
 * Voltages are millivolts, currents milliamps, everywhere. request(9)
 * asking for 9 mV instead of 9 V fails cleanly: no profile offers it.
 *
 * The USBPD block exists on several series (X035, L103/M103, V205, X305/X315,
 * H41x, M030 - two register placements, per-series CC pads), so this library
 * is not X035-specific; usbpd_hw.h says where the block lives on each.
 *
 * Board note: keep the CC lines short. A bench lead from CC to a probe pin
 * (measured on the WeAct board) loads them enough that no message decodes.
 */
#pragma once

#include <Arduino.h>
#include <stdint.h>

#if defined(CH32RV_BOARD_NO_USB_PD)
#error "This board must not use USB PD: the parts on its VBUS do not stand more than 5 V. It gets 5 V without this library."
#endif

#include "internal/pd_frames.h"
/* Where (and whether) this part's USBPD block lives. Included here so a
 * sketch can feature-test the same way the driver does:
 *     #ifdef CH32RV_USBPD_BASE
 */
#include "internal/usbpd_hw.h"

/* What kind of supply a profile is. */
enum class CH32RVUsbPdSupply : uint8_t {
    Fixed = PD_SUPPLY_FIXED,       /* one voltage, e.g. "9 V at up to 3 A"        */
    Pps = PD_SUPPLY_PPS,           /* adjustable range in 20 mV steps (the APDO)  */
    Battery = PD_SUPPLY_BATTERY,   /* a voltage range with a power cap            */
    Variable = PD_SUPPLY_VARIABLE, /* a voltage range, unregulated, not settable  */
    Unknown = PD_SUPPLY_UNKNOWN,   /* an APDO this library does not speak (AVS)   */
};

/* One profile of an advertisement - the charger's (CH32RVUsbPd) or our own
 * (CH32RVUsbPdSource). Field names carry their unit on purpose: p.max_mv
 * cannot be misread the way p.maxVoltage can. min_mv == max_mv for a fixed
 * profile; max_mw only for Battery, whose current depends on the voltage;
 * raw is the word as received, for logging and bug reports. */
struct CH32RVUsbPdProfile {
    CH32RVUsbPdSupply kind;
    uint16_t min_mv;
    uint16_t max_mv;
    uint16_t max_ma;         /* 0 for battery profiles */
    uint32_t max_mw;         /* 0 except for battery profiles */
    uint32_t raw;
};

/* "fixed", "pps", "battery", "variable" or "unknown". */
inline const char *ch32rv_usbpd_supply_name(CH32RVUsbPdSupply kind)
{
    return pd_supply_name(static_cast<uint8_t>(kind));
}

inline CH32RVUsbPdProfile ch32rv_usbpd_profile(const pd_pdo_t &p)
{
    return {static_cast<CH32RVUsbPdSupply>(p.kind), p.min_mv, p.max_mv, p.max_ma, p.max_mw, p.raw};
}

namespace arduino {

class CH32RVUsbPd {
public:
    /* Start CC detection. False when this part has no USBPD block brought up
     * (see usbpd_hw.h). */
    bool begin();
    void end();

    /* A source is attached (CC shows its pull-up). True as well for a
     * Type-C charger that never speaks PD - ready() tells the two apart. */
    bool connected();

    /* An explicit contract is in place (the source sent PS_RDY), so the
     * profiles below describe this charger and voltage()/current() are live.
     * False while a renegotiation is under way. */
    bool ready();

    /* The source's advertisement, in the order it was sent. Index 0 is the
     * 5 V fixed profile the spec requires every source to list first. */
    uint8_t profileCount() const;
    CH32RVUsbPdProfile profile(uint8_t index) const;

    /* Ask for a voltage, and wait (up to about 1.5 s) for the answer. Fixed
     * profiles match exactly; a PPS profile takes anything inside its range
     * (20 mV steps, truncated). milliamps = 0 means "whatever the profile
     * offers". A fixed level wins over a PPS range holding the same voltage.
     * False when nothing fits or the source refused - the previous contract
     * then stands. request(8000) on a 5/9/12 V charger without PPS is false,
     * not "9 V is close enough". */
    bool request(uint16_t millivolts, uint16_t milliamps = 0);

    /* The same, naming the profile - for a PPS range when a fixed level also
     * matches, or a specific entry from a listing. millivolts is required for
     * PPS profiles and ignored for fixed ones. */
    bool requestProfile(uint8_t index, uint16_t millivolts = 0,
                        uint16_t milliamps = 0);

    /* What the contract says - a promise, not a measurement. 0 before
     * ready(). After a successful request(): the values the source accepted,
     * in the Request's own steps (PPS: 20 mV / 50 mA, truncated). */
    uint16_t voltage() const;
    uint16_t current() const;

    /* The profile the contract is on (an index for profile()), -1 without one. */
    int8_t contractProfile() const;

    /* The contract is on a PPS profile (kept alive by the system service). */
    bool pps() const;

    /* One step of the driver's heartbeat: attach and detach detection, the
     * spec's timers, retransmission, and the PPS keepalive. Not needed - the
     * system service begin() attached runs the same step from delay() and the
     * return of loop(). Kept for a sketch that wants to step it explicitly. */
    void maintain();

private:
    friend struct CH32RVUsbPdIrq;   /* the USBPD vector, CH32RVUsbPd.cpp */
    void irq();
};

}  // namespace arduino

extern arduino::CH32RVUsbPd USBPD;

#include "CH32RVUsbPdSource.h"
