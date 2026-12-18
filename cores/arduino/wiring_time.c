/* Clock setup and the millis/micros/delay family.
 *
 * The generated clock configuration selects the internal oscillator or PLL.
 * F_CPU is the target HCLK and the AHB prescaler is *derived* from it, so a
 * different clock is a boards.txt change and nothing else - which is the whole
 * point, because the clock menu that comes later is then just more boards.txt
 * lines. A ratio the hardware cannot encode is a compile error rather than a
 * runtime surprise: a wrong HCLK shows up as garbled Serial output, since the
 * baud divisor is computed from F_CPU, and that is expensive to debug.
 */
#include "Arduino.h"
#include "internal/ch32rv_v3f.h"
#include "internal/ch32rv_clock.h"
#include "internal/ch32rv_service.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_vio18.h"
#ifndef CH32RV_CLOCK_INIT
#error "CH32RV_CLOCK_INIT is required (see build.clock_init in boards.txt)"
#endif
#include CH32RV_GENERATED_(CH32RV_CLOCK_INIT)
#include "internal/ch32rv_interrupt.h"
#include "internal/ch32rv_stack.h"
#include "ch32rv_priority.h"

/* Where the PLL word goes: RCC_CFGR0, or (CH32H41x) RCC_PLLCFGR. */
#ifdef CH32RV_CLOCK_PLL_ADDR
#define CH32RV_CLOCK_PLL_REG CH32RV_REG32(CH32RV_CLOCK_PLL_ADDR)
#else
#define CH32RV_CLOCK_PLL_REG CH32RV_RCC_CFGR0
#endif
#ifndef CH32RV_CLOCK_FPRE_MASK
#define CH32RV_CLOCK_FPRE_MASK 0u
#define CH32RV_CLOCK_FPRE_VALUE 0u
#endif

#ifndef CH32RV_FLASH_LATENCY
#error "CH32RV_FLASH_LATENCY is required (see build.core_defines in boards.txt)"
#endif

/* What SysTick counts. Every family but CH32V103 can be told to count HCLK;
 * V103 has no such bit and is fixed at HCLK/8. */
#include "internal/ch32rv_ticks.h"   /* CH32RV_SYSTICK_HZ */
#include "internal/ch32rv_tick_hook.h"
#if CH32RV_SYSTICK_V103
#if (F_CPU / 8u) < 1000000u
#error "F_CPU below 8 MHz leaves CH32V103's SysTick under 1 MHz, which micros() \
cannot divide by."
#endif
#endif

#define CH32RV_TICKS_PER_MS ((uint32_t)(CH32RV_SYSTICK_HZ / 1000u))
#define CH32RV_TICKS_PER_US ((uint32_t)(CH32RV_SYSTICK_HZ / 1000000u))

static volatile uint32_t ch32rv_millis_counter;
volatile ch32rv_tick_hook_fn ch32rv_tick_hook;

/* Where the current millisecond began on the counter. SysTick runs free and
 * the handler moves the compare on by a millisecond: rewinding the counter
 * there instead lost the ticks between the match and the write every
 * millisecond (+1000 ppm slow on V103 at 72 MHz and V307 at 144 MHz), and the
 * hardware's own reload (STRE) would wrap it under micros() while interrupts
 * are off. Only the low word is kept: the handler takes the high word of a
 * 64-bit counter from the counter itself. */
static volatile uint32_t ch32rv_systick_base;

static inline void ch32rv_systick_compare(uint32_t lo, uint32_t hi)
{
#if CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_WRITE8(0x0Cu, lo);
    CH32RV_SYSTICK_WRITE8(0x10u, hi);
#else
    CH32RV_SYSTICK_CMP = lo;
#if CH32RV_SYSTICK_64
    CH32RV_SYSTICK_CMP_HI = hi;
#else
    (void)hi;
#endif
#endif
}

/* CH32H417 has one SysTick per core: SysTick0 (this address) is the V3F's,
 * vector SysTick0_Handler, and its status word is shared - bit 0 is the
 * V3F's match, bit 1 the V5F's (SysTick1). Clear only ours there. */
#if defined(CH32RV_IRQN_SysTick1) && defined(CH32RV_RUN_V5F)
#define CH32RV_IRQN_SYSTICK      CH32RV_IRQN_SysTick1
#define CH32RV_SYSTICK_HANDLER   SysTick1_Handler
#define CH32RV_SYSTICK_SR_CLEAR() (CH32RV_SYSTICK_SR &= ~2u)
#elif defined(CH32RV_IRQN_SysTick0)
#define CH32RV_IRQN_SYSTICK      CH32RV_IRQN_SysTick0
#define CH32RV_SYSTICK_HANDLER   SysTick0_Handler
#define CH32RV_SYSTICK_SR_CLEAR() (CH32RV_SYSTICK_SR &= ~1u)
#else
#define CH32RV_IRQN_SYSTICK      CH32RV_IRQN_SysTick
#define CH32RV_SYSTICK_HANDLER   SysTick_Handler
#define CH32RV_SYSTICK_SR_CLEAR() (CH32RV_SYSTICK_SR = 0u)
#endif

#if defined(CH32RV_BOOT_HOLD_MS) && CH32RV_BOOT_HOLD_MS > 0
/* A wait at power-on and every reset, before SystemInit() changes the clock
 * or anything uses a pin: crt0 calls it once, when the build sets
 * -DCH32RV_BOOT_HOLD_MS=<ms>. For an image under test that may stop a debugger
 * from attaching (a clock the probe cannot follow, the debug pins taken):
 * NRST plus this long gives connect-under-reset time to halt it. Counted with
 * SysTick on the reset clock: HSI divided by the AHB prescaler as reset left it
 * (/3 on V00x, /6 on X035, /1 on the STM32F1-shaped families, read with the
 * chip held in reset). A busy loop counted in turns took 5-25 times as long:
 * it assumed HSI at four cycles a turn, and ran at 8 MHz on V00x / X035 at 7-15
 * cycles a turn. SysTick is put back as reset left it for SystemInit(). */
void ch32rv_boot_hold(void)
{
    const uint32_t hpre = (CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_HPRE_MASK) >> 4;
#if CH32RV_HPRE_LINEAR
    const uint32_t div = hpre <= 0xAu ? hpre + 1u : 1u << (hpre - 7u);
#else
    const uint32_t div = hpre < 8u ? 1u : hpre <= 0xBu ? 1u << (hpre - 7u) : 1u << (hpre - 6u);
#endif
#if CH32RV_SYSTICK_V103
    const uint32_t per_ms = CH32RV_HSI_HZ / div / 8000u; /* its source is fixed at HCLK / 8 */
#else
    const uint32_t per_ms = CH32RV_HSI_HZ / div / 1000u;
#endif
    const uint32_t ticks = (uint32_t)CH32RV_BOOT_HOLD_MS * per_ms;
    CH32RV_SYSTICK_CTLR = 0u;
#if CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_WRITE8(0x04u, 0u);
    CH32RV_SYSTICK_CTLR = CH32RV_SYSTICK_CTLR_STE;
#else
    CH32RV_SYSTICK_CNT = 0u;
    CH32RV_SYSTICK_CTLR = CH32RV_SYSTICK_CTLR_STE | CH32RV_SYSTICK_CTLR_STCLK;
#endif
    while (CH32RV_SYSTICK_CNT < ticks) {
    }
    CH32RV_SYSTICK_CTLR = 0u;
#if CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_WRITE8(0x04u, 0u);
#else
    CH32RV_SYSTICK_CNT = 0u;
#endif
}
#endif

#ifdef CH32RV_CLOCK_HSE_HZ
/* Clock Source = HSE: 1 while SYSCLK comes from the crystal, 0 when it did not
 * start and the same CPU Clock entry runs off HSI instead (same SYSCLK, HCLK
 * and wait states - the generator checks). Set by every SystemInit(), so a
 * crystal that starts on a later attempt (the clock guard below runs
 * SystemInit() again) is taken up then. */
uint8_t ch32rv_clock_on_hse;

/* HSEON, then HSERDY within a bound. The bench's crystals took 0.9-2.5 ms
 * (2026-10-28, V003 / V006 / V103 / V203 / V205 / V307 / L103 / X315 / H417);
 * the bound is about 10 ms on HSI at 48 MHz and longer at 8 or 24. A part
 * without a crystal gives up here and keeps HSEON off. */
static int ch32rv_hse_start(void)
{
    CH32RV_RCC_CTLR |= CH32RV_RCC_CTLR_HSEON;
    for (uint32_t n = 0; n < 0x20000u; n++) {
        if (CH32RV_RCC_CTLR & CH32RV_RCC_CTLR_HSERDY) {
            return 1;
        }
    }
    CH32RV_RCC_CTLR &= ~CH32RV_RCC_CTLR_HSEON;
    return 0;
}
#endif

void SystemInit(void)
{
    /* Put RCC back where reset leaves it before touching anything. This used
     * to be one line - enable HSI - on the theory that the rest was already at
     * its default. It is not: a program that ran before can leave HSE and the
     * PLL running, and reflashing does not clear them.
     *
     * That is not cosmetic. PLLSRC and PLLMULL are read-only while PLLON is
     * set, so the PLL configuration written below is silently ignored and the
     * part keeps whatever multiplier it already had. Measured on CH32V103: a
     * leftover HSE x9 survived, RCC->CFGR0's upper half never changed, and the
     * core ran at a frequency it had not chosen.
     *
     * The sequence is EVT's own and differs per family, so it is generated
     * (clock_init_<family>.h, from clock_init.csv). */
    /* Start from a known clock, whatever the last program left running. The
     * reset that brought us here is not necessarily a power-on: CH32RV.restart()
     * (a PFIC system-reset) and an IWDG watchdog reset both restart the core
     * WITHOUT resetting RCC on the V20x/V30x parts - measured on CH32V203,
     * where CFGR0 still reads SYSCLK-from-PLL after restart(). Left alone, the
     * generated reset macro below then clears PLLON while the PLL is still the
     * system clock, and the reconfiguration that follows lands on a glitched
     * clock - the UART came out ~1.25x fast and unstable, so the console was
     * unreadable after any software or watchdog reset.
     *
     * The fix is a specification, not a special case: bring SYSCLK to HSI and
     * confirm the switch (SWS) before touching anything else, every boot. HSI
     * is a valid source until we are off the PLL, so this is safe from the PLL
     * state too; and where we are already on HSI (a real power-on) both waits
     * fall straight through. From here the reset macro and the PLL bring-up
     * run from one fixed starting point regardless of what caused the reset. */
    CH32RV_RCC_CTLR |= CH32RV_RCC_CTLR_HSION;
    while ((CH32RV_RCC_CTLR & CH32RV_RCC_CTLR_HSIRDY) == 0u) {
    }
    CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~CH32RV_RCC_CFGR0_SW_MASK) |
                     CH32RV_RCC_CFGR0_SW_HSI;
    while ((CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_SWS_MASK) !=
           (CH32RV_RCC_CFGR0_SW_HSI << 2)) {
    }

    CH32RV_CLOCK_INIT_RESET();
    while ((CH32RV_RCC_CTLR & CH32RV_RCC_CTLR_HSIRDY) == 0u) {
    }

    /* The setting this boot runs: the CPU Clock entry's HSI one, or with
     * Clock Source = HSE its crystal one when the crystal starts. */
#ifdef CH32RV_CLOCK_HSE_HZ
    ch32rv_clock_on_hse = (uint8_t)ch32rv_hse_start();
    const int on_hse = ch32rv_clock_on_hse;
    const int use_pll = on_hse ? CH32RV_CLOCK_HSE_USE_PLL : CH32RV_CLOCK_USE_PLL;
    const uint32_t pll_mask = on_hse ? CH32RV_CLOCK_HSE_PLL_MASK : CH32RV_CLOCK_PLL_MASK;
    const uint32_t pll_value = on_hse ? CH32RV_CLOCK_HSE_PLL_VALUE : CH32RV_CLOCK_PLL_VALUE;
#else
    const int on_hse = 0;
    const int use_pll = CH32RV_CLOCK_USE_PLL;
    const uint32_t pll_mask = CH32RV_CLOCK_PLL_MASK;
    const uint32_t pll_value = CH32RV_CLOCK_PLL_VALUE;
#endif
    (void)on_hse;
    (void)use_pll;
    (void)pll_mask;
    (void)pll_value;

    /* Wait states first: the core comes out of reset on a divided clock, and
     * the prescaler below may raise it. Too few wait states at 48 MHz makes the
     * CPU fetch garbage - measured on CH32X035, which needs two and hangs
     * before setup() without them. Too many are merely slow, which is why
     * CH32RV_FLASH_LATENCY is sized for the family's fastest clock and left alone
     * when F_CPU asks for a slower one, and why setting it before the switch is
     * safe rather than after.
     *
     * Families whose flash needs no wait states have a zero mask and are not
     * touched at all: EVT never writes ACTLR on CH32V20x/V307/V407, so what
     * the low bits mean there is not established. */
#if CH32RV_FLASH_ACTLR_LATENCY_MASK
    /* Only up here; down only once the prescaler below has slowed HCLK. A
     * probe's attach or the previous image may leave HSI undivided: V006's
     * 8 MHz entry (HSI 24 MHz / 3, no wait state) lowered the wait states
     * first and ran 24 MHz on none - SysTick stopped or the part hung, now and
     * then (2026-11-13). */
    if ((CH32RV_FLASH_ACTLR & (uint32_t)CH32RV_FLASH_ACTLR_LATENCY_MASK) < (uint32_t)CH32RV_FLASH_LATENCY) {
        CH32RV_FLASH_ACTLR = (CH32RV_FLASH_ACTLR & ~(uint32_t)CH32RV_FLASH_ACTLR_LATENCY_MASK) |
                           CH32RV_FLASH_LATENCY;
    }
#endif
#ifdef CH32RV_CLOCK_ACTLR_ADDR
    /* The flash clock divider: CH32H41x's SCK_CFG (HCLK / 2 as EVT sets it for
     * 400 MHz), CH32V407's SCKMOD - which sits behind the FLASH keys, so the
     * family's header brackets it (clock_init_<family>.h). Slower than needed
     * is safe while still on HSI, so it goes in before the PLL. */
#ifdef CH32RV_CLOCK_FLASH_UNLOCK
    CH32RV_CLOCK_FLASH_UNLOCK();
#endif
    CH32RV_REG32(CH32RV_CLOCK_ACTLR_ADDR) =
        (CH32RV_REG32(CH32RV_CLOCK_ACTLR_ADDR) & ~(uint32_t)CH32RV_CLOCK_ACTLR_MASK) |
        CH32RV_CLOCK_ACTLR_VALUE;
#ifdef CH32RV_CLOCK_FLASH_RELOCK
    CH32RV_CLOCK_FLASH_RELOCK();
#endif
#endif

    /* APB1 and APB2 stay at /1 unless the CPU Clock entry divides them - APB2
     * for the ADC, APB1 for I2C (internal/ch32rv_bus_clock.h).
     *
     * EVT does not do this: CH32V103/V20x/V30x/L103 set PPRE1=/2 at every PLL
     * frequency, /1 only at 24 MHz. That is exactly where STM32F1's 36 MHz
     * APB1 ceiling falls, and these families are STM32F1-shaped, whereas
     * CH32V205 (/1 to 192 MHz) and CH32V407 (/1 to 480 MHz) are not and do not
     * halve anything. The datasheets are unambiguous that /1 is in spec -
     * operating_conditions.csv gives F_PCLK1 max == F_HCLK max on every one of
     * them (CH32V103 80, CH32L103 96, CH32V20x and CH32V30x 144). So this
     * follows the datasheet rather than EVT.
     *
     * If APB1 has a lower hardware ceiling than the device-data contract,
     * PCLK1 stops
     * being F_CPU and USART2-5, I2C, SPI2/3 and the APB1 timers each need
     * their own divisor - which is why this is worth settling before it
     * spreads. */
    /* CH32H41x: FPRE (this core and HCLK) before the PLL raises SYSCLK. */
    /* One store: clearing first would pass through HPRE = /1. */
    CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~(CH32RV_RCC_CFGR0_SW_MASK | CH32RV_RCC_CFGR0_HPRE_MASK |
                                             CH32RV_RCC_CFGR0_PPRE1_MASK | CH32RV_RCC_CFGR0_PPRE2_MASK |
                                             CH32RV_CLOCK_FPRE_MASK)) |
                       CH32RV_RCC_CFGR0_SW_HSI | CH32RV_RCC_CFGR0_HPRE(CH32RV_HPRE_FIELD) |
                       CH32RV_CLOCK_FPRE_VALUE | CH32RV_PPRE1_FIELD | CH32RV_PPRE2_FIELD;
    while ((CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_SWS_MASK) !=
           (CH32RV_RCC_CFGR0_SW_HSI << 2)) {
    }
#if CH32RV_FLASH_ACTLR_LATENCY_MASK
    CH32RV_FLASH_ACTLR = (CH32RV_FLASH_ACTLR & ~(uint32_t)CH32RV_FLASH_ACTLR_LATENCY_MASK) |
                       CH32RV_FLASH_LATENCY;
#endif

#ifdef CH32RV_CLOCK_HSE_SEQUENCE
    /* CH32X315 / CH32V407 with Clock Source = HSE: EVT's HSE setter, its
     * steps in its order (clock_init_<family>.h). X315 takes the PLL from the
     * USBHS / USBSS PLL, and V407's 120 / 240 MHz SYSCLK comes from the
     * USBHS PLL off the 25 MHz crystal (no main-PLL multiplier makes them),
     * so the crystal setting is not the HSI one with another PLL word. The
     * crystal is on already; the steps' own HSEON is a no-op. */
    if (on_hse && use_pll) {
        CH32RV_CLOCK_HSE_SEQUENCE();
    } else
#endif
    {
/* The flag, not the value: CH32V30x_D8C encodes a x18 multiplier as field
 * 0 (RCC_PLLMULL18_EXTEN), so a zero PLL word is a real configuration. */
#if CH32RV_CLOCK_USE_PLL && defined(CH32RV_CLOCK_SEQUENCE)
    /* CH32X315: the PLL is the USBHS / USBSS PLL's output, the flash clock
     * divider moves with it, and the steps are EVT's setter's own, in its
     * order (clock_init_<family>.h, from ch32-device-data clock_init.csv),
     * ending on the switch to the PLL and its SWS wait. */
    CH32RV_CLOCK_SEQUENCE();
#else
    if (use_pll) {
    /* Some families gate the oscillator's path into the PLL from outside RCC:
     * CH32L103/V103/V205/V20x/V30x take HSI/2 unless EXTEN_PLL_HSI_PRE says
     * otherwise, and every HSI multiplier the tables list assumes the whole
     * oscillator. Without this, SYSCLK comes out at half. The register is not
     * even called the same thing on all of them (CH32V205 spells it CTLR0),
     * so its address arrives as a number rather than a name. */
#if CH32RV_CLOCK_EXTEN_ADDR
    if (!on_hse) {
        CH32RV_REG32(CH32RV_CLOCK_EXTEN_ADDR) |= (uint32_t)CH32RV_CLOCK_EXTEN_BITS;
    }
#endif
    CH32RV_CLOCK_PLL_REG = (CH32RV_CLOCK_PLL_REG & ~pll_mask) | pll_value;
    CH32RV_RCC_CTLR |= CH32RV_RCC_CTLR_PLLON;
    while ((CH32RV_RCC_CTLR & CH32RV_RCC_CTLR_PLLRDY) == 0u) {
    }
#ifdef CH32RV_CLOCK_SYSPLL_SEL_MASK
    /* CH32H41x: SYSPLL is a mux of its own (PLL, the USBHS / ETH / SerDes /
     * USBSS PLLs), switched with its output gate closed - EVT's order. */
    CH32RV_CLOCK_PLL_REG &= ~(uint32_t)CH32RV_CLOCK_SYSPLL_GATE;
    CH32RV_CLOCK_PLL_REG &= ~(uint32_t)CH32RV_CLOCK_SYSPLL_SEL_MASK;
    while ((CH32RV_CLOCK_PLL_REG & (uint32_t)CH32RV_CLOCK_SYSPLL_SEL_MASK) != 0u) {
    }
    CH32RV_CLOCK_PLL_REG |= (uint32_t)CH32RV_CLOCK_SYSPLL_GATE;
#endif
#ifdef CH32RV_CLOCK_SYSPLL_ADDR
    /* CH32V407: the PLL reaches SYSCLK through CFGR2 - its source and divider,
     * confirmed, then the gate opened - EVT's SetSYSCLK_*_HSI order. */
    CH32RV_REG32(CH32RV_CLOCK_SYSPLL_ADDR) =
        (CH32RV_REG32(CH32RV_CLOCK_SYSPLL_ADDR) & ~(uint32_t)CH32RV_CLOCK_SYSPLL_MASK) |
        CH32RV_CLOCK_SYSPLL_VALUE;
    while ((CH32RV_REG32(CH32RV_CLOCK_SYSPLL_ADDR) & CH32RV_CLOCK_SYSPLL_POLL_MASK) !=
           CH32RV_CLOCK_SYSPLL_POLL_VALUE) {
    }
    CH32RV_REG32(CH32RV_CLOCK_SYSPLL_ADDR) |= (uint32_t)CH32RV_CLOCK_SYSPLL_ON;
#endif
    CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~CH32RV_RCC_CFGR0_SW_MASK) |
                     CH32RV_RCC_CFGR0_SW_PLL;
    while ((CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_SWS_MASK) !=
           (CH32RV_RCC_CFGR0_SW_PLL << 2)) {
    }
    } else if (on_hse) {
        /* The crystal itself as SYSCLK (EVT's SetSysClockToHSE). */
        CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~CH32RV_RCC_CFGR0_SW_MASK) |
                         CH32RV_RCC_CFGR0_SW_HSE;
        while ((CH32RV_RCC_CFGR0 & CH32RV_RCC_CFGR0_SWS_MASK) !=
               (CH32RV_RCC_CFGR0_SW_HSE << 2)) {
        }
    }
#endif
    }

    /* 1 kHz tick off HCLK - or HCLK/8 on CH32V103, which cannot select.
     * Once: SystemInit() also runs again when a probe's attach rewrote the
     * clock (the SysTick handler's clock guard) and after a sleep, and setting
     * SysTick up again there put its counter back to 0 - ch32rv_ticks() users
     * (delayMicroseconds(), a sketch timing with it) saw one jump of a whole
     * 32-bit wrap per attach (WCH-LinkE, found by [ch32rv] 2026-12-01). The
     * counter runs on HCLK whatever the clock was, so it stays as it is.
     * Told by a flag in .bss, cleared by every start, not by SysTick's own
     * enable bit: whether a reset clears the core-private SysTick is not
     * something to lean on. */
    static bool systick_set;
    if (!systick_set) {
    systick_set = true;
    CH32RV_SYSTICK_CTLR = 0u;
#if !CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_SR_CLEAR();
#endif
#if CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_WRITE8(0x04u, 0u);
    CH32RV_SYSTICK_WRITE8(0x08u, 0u);
#else
    CH32RV_SYSTICK_CNT = 0u;
#if CH32RV_SYSTICK_64
    CH32RV_SYSTICK_CNT_HI = 0u;
#endif
#endif
    ch32rv_systick_compare(CH32RV_TICKS_PER_MS, 0u);
    ch32rv_systick_base = 0u;
    /* The least urgent level (ch32rv_priority.h): every other interrupt, the
     * USARTs' receive above all, takes the CPU from the tick and the hook it
     * runs. At the same level the mailbox consoles' hook (26.6 us on CH32V006
     * with a host polling) held a byte at 1 Mbaud past the next one and the
     * USART overran: 8 of 40 receptions lost bytes, none with the tick one
     * level below (2026-12-01). Set once: a sketch's own choice stays. */
    CH32RV_PFIC_IPRIOR(CH32RV_IRQN_SYSTICK) = CH32RV_IRQ_PRIORITY(CH32RV_IRQ_PREEMPT_LEVELS - 1u);
    }
    ch32rv_irq_enable(CH32RV_IRQN_SYSTICK);
#if defined(CH32RV_HAS_VIO18) && defined(CH32RV_VIO18_MV)
    /* The VIO18 Supply menu: before setup() drives any of those pins. */
    (void)ch32rv_vio18_set_mv(CH32RV_VIO18_MV);
#endif
#if CH32RV_SYSTICK_V103
    /* STE is the whole configuration here: the other two bits do not exist
     * (writing 0x7 reads back 0x1), the PFIC enable above is what lets the
     * match through, and the source is fixed. EVT's SYSTICK_Interrupt example
     * does exactly this. Writing it again while it runs changes nothing. */
    CH32RV_SYSTICK_CTLR = CH32RV_SYSTICK_CTLR_STE;
#else
    CH32RV_SYSTICK_CTLR = CH32RV_SYSTICK_CTLR_STE | CH32RV_SYSTICK_CTLR_STIE |
                        CH32RV_SYSTICK_CTLR_STCLK;
#endif
}

/* Whether RCC still runs the clock SystemInit() chose: source, AHB/APB
 * prescalers and, with the PLL, its configuration.
 *
 * A WCH-LinkE rewrites these on a running target every time it attaches
 * (monitor on a debug-module console, gdb, `ch32rv target info`), and never
 * puts them back - measured from inside on V203 (CFGR0 0x0028000A ->
 * 0x0034040A), L103 (0 -> 0x001C040A, millis 8x fast) and V006 (HSI 24 MHz ->
 * PLL 48 MHz). Afterwards the UART baud rate, millis() and every timer are
 * wrong until something re-runs the clock setup. The core has no API that
 * changes the clock at run time, so any other value is foreign. */
static inline int ch32rv_clock_is_ours(void)
{
    const uint32_t cfgr0 = CH32RV_RCC_CFGR0;
#ifdef CH32RV_CLOCK_HSE_HZ
    /* The setting SystemInit() chose: the crystal's, or HSI's when it did not
     * start. */
    const int use_pll = ch32rv_clock_on_hse ? CH32RV_CLOCK_HSE_USE_PLL : CH32RV_CLOCK_USE_PLL;
    const uint32_t pll_mask = ch32rv_clock_on_hse ? CH32RV_CLOCK_HSE_PLL_MASK : CH32RV_CLOCK_PLL_MASK;
    const uint32_t pll_value = ch32rv_clock_on_hse ? CH32RV_CLOCK_HSE_PLL_VALUE : CH32RV_CLOCK_PLL_VALUE;
    const uint32_t sw = use_pll ? CH32RV_RCC_CFGR0_SW_PLL
                      : ch32rv_clock_on_hse ? CH32RV_RCC_CFGR0_SW_HSE : CH32RV_RCC_CFGR0_SW_HSI;
#else
    const int use_pll = CH32RV_CLOCK_USE_PLL;
    const uint32_t pll_mask = CH32RV_CLOCK_PLL_MASK;
    const uint32_t pll_value = CH32RV_CLOCK_PLL_VALUE;
    const uint32_t sw = use_pll ? CH32RV_RCC_CFGR0_SW_PLL : CH32RV_RCC_CFGR0_SW_HSI;
#endif
    if ((cfgr0 & CH32RV_RCC_CFGR0_SWS_MASK) != (sw << 2)) {
        return 0;
    }
    if ((cfgr0 & (CH32RV_RCC_CFGR0_HPRE_MASK | CH32RV_RCC_CFGR0_PPRE1_MASK |
                  CH32RV_RCC_CFGR0_PPRE2_MASK | CH32RV_CLOCK_FPRE_MASK)) !=
        (CH32RV_RCC_CFGR0_HPRE(CH32RV_HPRE_FIELD) | CH32RV_CLOCK_FPRE_VALUE | CH32RV_PPRE1_FIELD |
         CH32RV_PPRE2_FIELD)) {
        return 0;
    }
    if (use_pll) {
        if ((CH32RV_CLOCK_PLL_REG & pll_mask) != pll_value) {
            return 0;
        }
#ifdef CH32RV_CLOCK_SYSPLL_SEL_MASK
        if ((CH32RV_CLOCK_PLL_REG & (uint32_t)CH32RV_CLOCK_SYSPLL_SEL_MASK) != 0u) {
            return 0;
        }
#endif
    }
    return 1;
}

CH32RV_INTERRUPT void CH32RV_SYSTICK_HANDLER(void)
{
#if CH32RV_STACK_CHECK
    ch32rv_stack_check();           /* the Stack Check menu: resets on an overflow */
#endif
    /* Put the clock back within a millisecond of a probe moving it. Here and
     * not between loop() calls, because a sketch blocked in delay(), a busy
     * wait or a stalled SerialDMSeq write never gets back to loop() - on V006
     * that left the UART garbled for 4 s. One register read per tick; the
     * few-hundred-microsecond SystemInit() runs once per attach. */
    if (!ch32rv_clock_is_ours()) {
        SystemInit();
        return;                     /* the match is still pending: taken again at once, and counted there */
    }
#if !CH32RV_SYSTICK_V103
    CH32RV_SYSTICK_SR_CLEAR();
#endif
    /* Every millisecond the counter has passed, then the compare one ahead
     * of it. A compare written as the counter reaches it is caught by the
     * second look; a match on a half-written compare only enters here with
     * nothing due.
     *
     * How far the counter is past base is taken unsigned: SysTick keeps
     * counting while a debugger holds the hart at a breakpoint or interrupts
     * stay off, and a signed 32-bit difference turned negative after 2^31
     * ticks (14.9 s at 144 MHz) - the handler then left the compare behind
     * the counter, millis() stopped and delay() never returned (V307 / V203,
     * 2026-11-30). The time missed is added at once, a second at a go, so a
     * long halt costs a few hundred turns once. Over the low 32 bits only:
     * 64-bit arithmetic pulls in __udivdi3 and the shift helpers (about
     * 800 bytes on V203 / X035 / V307). So a halt of 2^32 ticks or more (30 s
     * at 144 MHz, 89 s at 48 MHz) loses those whole wraps from millis(); the
     * high word of a 64-bit counter is then taken from the counter itself,
     * so the compare is never left behind. */
    uint32_t base = ch32rv_systick_base;
    uint32_t ms = ch32rv_millis_counter;
    uint32_t now, elapsed, next;
#if CH32RV_SYSTICK_V103 || CH32RV_SYSTICK_64
    uint32_t now_hi;
#endif
    for (;;) {
#if CH32RV_SYSTICK_V103 || CH32RV_SYSTICK_64
        do {
            now_hi = CH32RV_SYSTICK_CNT_HI;
            now = CH32RV_SYSTICK_CNT;
        } while (now_hi != CH32RV_SYSTICK_CNT_HI);
#else
        now = CH32RV_SYSTICK_CNT;
#endif
        elapsed = now - base;
        while (elapsed >= CH32RV_TICKS_PER_MS * 1000u) {
            /* Kept a loop: clang otherwise turns it into a division. */
            __asm__("" : "+r"(elapsed));
            elapsed -= CH32RV_TICKS_PER_MS * 1000u;
            base += CH32RV_TICKS_PER_MS * 1000u;
            ms += 1000u;
        }
        while (elapsed >= CH32RV_TICKS_PER_MS) {
            __asm__("" : "+r"(elapsed));
            elapsed -= CH32RV_TICKS_PER_MS;
            base += CH32RV_TICKS_PER_MS;
            ms++;
        }
        /* base is now at most a millisecond behind now (in the low word). */
        next = base + CH32RV_TICKS_PER_MS;
#if CH32RV_SYSTICK_V103 || CH32RV_SYSTICK_64
        /* The high word of base: now's, or the one before when the low word
         * wrapped between base and now. next carries once more past base. */
        const uint32_t base_hi = now_hi - (base > now);
        ch32rv_systick_compare(next, base_hi + (next < base));
#else
        ch32rv_systick_compare(next, 0u);
#endif
        if ((uint32_t)(CH32RV_SYSTICK_CNT - base) < CH32RV_TICKS_PER_MS) {
            break;
        }
    }
    /* Both at once: an interrupt that takes the CPU from here (the tick is
     * the least urgent) and reads micros() must not see one moved without
     * the other. */
    const uint32_t irq = ch32rv_irq_save();
    ch32rv_systick_base = base;
    ch32rv_millis_counter = ms;
    ch32rv_irq_restore(irq);
    /* The mailbox consoles' look, once a millisecond (internal/ch32rv_tick_hook.h). */
    const ch32rv_tick_hook_fn hook = ch32rv_tick_hook;
    if (hook) {
        hook();
    }
}

/* From the counter, as micros(): the tick is the least urgent interrupt, so
 * a handler that runs long holds it back, and millis() still moves meanwhile
 * (the whole milliseconds since the last tick added here). */
/* The milliseconds and the SysTick ticks since, read as one; millis() and micros() share it (one copy: a sketch
 * using both is 16 B smaller on CH32V003, 2026-12-03). */
static __attribute__((noinline)) uint32_t ms_and_ticks(uint32_t *ticks_out)
{
    uint32_t ms, ticks;

    do {
        ms = ch32rv_millis_counter;
        ticks = CH32RV_SYSTICK_CNT - ch32rv_systick_base;
    } while (ms != ch32rv_millis_counter);
    while (ticks >= CH32RV_TICKS_PER_MS) {
        /* Kept a loop: clang otherwise turns it into a division. */
        __asm__("" : "+r"(ticks));
        ticks -= CH32RV_TICKS_PER_MS;
        ms++;
    }
    *ticks_out = ticks;
    return ms;
}

unsigned long millis(void)
{
    uint32_t ticks;
    return ms_and_ticks(&ticks);
}

/* For the low-power code (ch32rv_power.c): SysTick, and so millis(), stops
 * while the chip sleeps deeply; what the wake source measured is added back.
 * And the clock is put back at once after waking, not at the next tick. */
void ch32rv_millis_advance(uint32_t ms)
{
    const uint32_t irq = ch32rv_irq_save();
    ch32rv_millis_counter += ms;
    ch32rv_irq_restore(irq);
}

void ch32rv_clock_check(void)
{
    if (!ch32rv_clock_is_ours()) {
        SystemInit();
    }
}

/* ticks -> microseconds without a division. QingKe V2 (CH32V003, rv32ec) has
 * neither divide nor multiply in hardware, and the runtime's division in the
 * old `ticks / CH32RV_TICKS_PER_US` made every micros() call cost several
 * microseconds: delayMicroseconds() on the V003 ran 16-17 us long with
 * 9-15 us of jitter (2026-09-22, OEP capture), against +3 us on the X035.
 * Strip the power of two out of the divisor, then multiply by a rounded-up
 * reciprocal and shift; the compiler turns the constant multiply into a few
 * shifts and adds. Exact for every ticks value below one millisecond for all
 * divisors the families use (checked for 8..240 ticks per us); the static
 * assertions below pin the endpoints for the divisor actually built. */
#define CH32RV_US_DIV_K   (CH32RV_TICKS_PER_US % 16u == 0u ? 4u : CH32RV_TICKS_PER_US % 8u == 0u ? 3u : \
                         CH32RV_TICKS_PER_US % 4u == 0u ? 2u : CH32RV_TICKS_PER_US % 2u == 0u ? 1u : 0u)
#define CH32RV_US_DIV_ODD (CH32RV_TICKS_PER_US >> CH32RV_US_DIV_K)
#define CH32RV_US_DIV_S   (CH32RV_US_DIV_ODD <= 9u ? 16u : CH32RV_US_DIV_ODD <= 15u ? 18u : 19u)
#define CH32RV_US_DIV_R   (((1u << CH32RV_US_DIV_S) + CH32RV_US_DIV_ODD - 1u) / CH32RV_US_DIV_ODD)
/* The multiply by the reciprocal is spelled out per bit, and each shifted
 * term goes through an empty asm: otherwise the compiler folds the shifts and
 * adds back into one multiply, and at -Oz on rv32ec calls __mulsi3 for it
 * (V003, 2026-11-12: two calls in micros(), whose extra microseconds made
 * CH32RVAdcStream's measured rate 7.5 % low) - the very cost this is meant to
 * remove. Each `((R >> b) & 1)` is a constant, so only the set bits of R
 * survive as a shift and an add. */
/* T wraps each term: CH32RV_MULC_PLAIN where the result must be a constant
 * expression (the static assertions below), CH32RV_OPAQUE_U32 in code. */
#define CH32RV_MULC_PLAIN(v) (v)
#define CH32RV_OPAQUE_U32(v) __extension__({ uint32_t ch32rv_v_ = (v); __asm__("" : "+r"(ch32rv_v_)); ch32rv_v_; })
#define CH32RV_MULC_BIT(x, R, b, T) (((R) >> (b)) & 1u ? T((uint32_t)(x) << (b)) : 0u)
#define CH32RV_MULC_T(x, R, T) (CH32RV_MULC_BIT(x, R, 0, T) + CH32RV_MULC_BIT(x, R, 1, T) + CH32RV_MULC_BIT(x, R, 2, T) + CH32RV_MULC_BIT(x, R, 3, T) + \
CH32RV_MULC_BIT(x, R, 4, T) + CH32RV_MULC_BIT(x, R, 5, T) + CH32RV_MULC_BIT(x, R, 6, T) + CH32RV_MULC_BIT(x, R, 7, T) + \
CH32RV_MULC_BIT(x, R, 8, T) + CH32RV_MULC_BIT(x, R, 9, T) + CH32RV_MULC_BIT(x, R, 10, T) + CH32RV_MULC_BIT(x, R, 11, T) + \
CH32RV_MULC_BIT(x, R, 12, T) + CH32RV_MULC_BIT(x, R, 13, T) + CH32RV_MULC_BIT(x, R, 14, T) + CH32RV_MULC_BIT(x, R, 15, T) + \
CH32RV_MULC_BIT(x, R, 16, T) + CH32RV_MULC_BIT(x, R, 17, T) + CH32RV_MULC_BIT(x, R, 18, T) + CH32RV_MULC_BIT(x, R, 19, T))
#define CH32RV_MULC(x, R) CH32RV_MULC_T(x, R, CH32RV_OPAQUE_U32)
_Static_assert(CH32RV_US_DIV_R < (1u << 20), "reciprocal wider than the spelled-out multiply");
#define CH32RV_US_FROM_TICKS_T(t, T) (CH32RV_MULC_T((uint32_t)(t) >> CH32RV_US_DIV_K, CH32RV_US_DIV_R, T) >> CH32RV_US_DIV_S)
#define CH32RV_US_FROM_TICKS(t) CH32RV_US_FROM_TICKS_T(t, CH32RV_OPAQUE_U32)
#define CH32RV_US_FROM_TICKS_CONST(t) CH32RV_US_FROM_TICKS_T(t, CH32RV_MULC_PLAIN)
_Static_assert(CH32RV_US_FROM_TICKS_CONST(CH32RV_TICKS_PER_MS - 1u) == 999u, "ticks->us reciprocal off at the top of the millisecond");
_Static_assert(CH32RV_US_FROM_TICKS_CONST(CH32RV_TICKS_PER_US) == 1u && CH32RV_US_FROM_TICKS_CONST(CH32RV_TICKS_PER_US - 1u) == 0u,
               "ticks->us reciprocal off at one microsecond");
_Static_assert(CH32RV_US_FROM_TICKS_CONST(CH32RV_TICKS_PER_US * 500u - 1u) == 499u, "ticks->us reciprocal off at half a millisecond");

/* Wraps every 2^32 us (about 71 minutes), same as the AVR core. Differences
 * stay correct across the wrap because the arithmetic is modulo 2^32. */
unsigned long micros(void)
{
    uint32_t ticks;
    const uint32_t ms = ms_and_ticks(&ticks);   /* a tick held back counts too (see millis()) */

    /* ms * 1000 spelled out the same way: the plain form calls __mulsi3 on rv32ec. */
    return CH32RV_MULC(ms, 1000u) + CH32RV_US_FROM_TICKS(ticks);
}

/* A busy wait's pause between polls. On the CH32H41x V5F, which has no data
 * cache, a loop reading the millisecond counter back to back holds that SRAM
 * bank and starves the V3F working there (bench, 2026-11-11: a V3F counting
 * in the same bank got 12.7 thousand counts a second instead of 10 million;
 * docs/dev/h417-cores-design.ja.md). nops touch no memory. Nothing elsewhere. */
#ifdef CH32RV_RUN_V5F
static inline void ch32rv_spin_pause(void)
{
    for (int i = 0; i < 32; i++) {
        __asm__ volatile("nop");
    }
}
#else
#define ch32rv_spin_pause() ((void)0)
#endif

void delay(unsigned long ms)
{
    const uint32_t start = ch32rv_millis_counter;

    /* The system services the libraries attached when they began
     * (ch32rv_service.h): USB, the IP stack, USB PD. Never the sketch's own
     * callbacks, and never nested - inside a service this only waits. */
    while ((uint32_t)(ch32rv_millis_counter - start) < (uint32_t)ms) {
        /* The services are the V5F's: never from the V3F (ch32rv_v3f.h). */
        if (ch32rv_services_run && !ch32rv_on_v3f()) {
            ch32rv_services_run();
        }
        yield();
        ch32rv_spin_pause();
    }
}

/* At least `us`. Below a millisecond the wait is counted in SysTick ticks:
 * counted in micros()'s whole microseconds, a wait of 1 ended anywhere in the
 * first one, and SoftSPI's 1 us half period came out 350 ns once on CH32H417
 * (2026-11-22, a wireskein glitch). Longer waits go by micros(), whose
 * microsecond of rounding is lost in them; the tick count of one would not
 * fit 32 bits on every clock. */
_Static_assert(CH32RV_TICKS_PER_US < (1u << 20), "ticks per microsecond wider than the spelled-out multiply");
void delayMicroseconds(unsigned int us)
{
    if (us < 1000u) {
        const uint32_t start = CH32RV_SYSTICK_CNT;
        const uint32_t ticks = CH32RV_MULC((uint32_t)us, CH32RV_TICKS_PER_US);
        while ((uint32_t)(CH32RV_SYSTICK_CNT - start) < ticks) {
            ch32rv_spin_pause();
        }
        return;
    }
    const uint32_t start = micros();

    while ((uint32_t)(micros() - start) < (uint32_t)us) {
        ch32rv_spin_pause();
    }
}

/* Weak so a sketch, or a cooperative scheduler, can take it over. delay()
 * calls it, which is the whole point: without the weak attribute a sketch that
 * defines its own yield() fails to link, and that is a contract several
 * libraries rely on. */
__attribute__((weak)) void yield(void)
{
}
