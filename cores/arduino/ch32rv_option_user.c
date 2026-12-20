/* Menus kept in the USER option byte, set at boot to what the image was built
 * for: the option bytes stay as they are across uploads, so the build has to
 * say what it wants, and the core makes the chip so before the sketch runs.
 *
 * - Flash / RAM Split of CH32V303/V307/V317 (RC, VC, WC, SC): the chip's
 *   320 KB of SRAM holds both the copy of flash the code runs from without
 *   wait states and the RAM, divided by bits [7:5] of USER (RM 32.4.6, Table
 *   32-4). The linker script is built for the menu's split, so the chip has
 *   to be set the same way before anything touches RAM past 32 KB - the stack
 *   sits at its top.
 * - Reset Pin of the families whose reset input is an option (V00x and M007,
 *   X033/X035, M030, X305/X315): USER [4:3] RST_MODE, X3x5's bit 3 CFGRSTEN.
 *   The reset pin or a GPIO.
 * - Watchdog: USER bit 0 IWDG_SW. 1 (factory) the independent watchdog starts
 *   when software starts it (CH32RV.wdtEnable()); 0 it runs from power-on and
 *   cannot be stopped.
 *
 * Reset Pin and Watchdog open on "keep" (nothing built in, the chip as it is
 * set); either value, the factory one too, is set here at boot.
 *
 * crt0 calls these before .data and .bss: no globals here. When the value
 * loaded at reset (FLASH_OBR) is another one, the option bytes are rewritten -
 * all eight halfwords as they were, USER's bits changed and its complement
 * with them - and the chip resets, which loads them. A split that cannot be
 * set stops (a loop a debugger can halt): when the option bytes already hold
 * it and the chip still runs another (128 KB + 192 KB on a lot without it),
 * and when the flash is read-protected. A reset pin that cannot be set is
 * left as it is and the sketch runs; so is a watchdog.
 *
 * ch32rv_option_user_set() (ch32rv_option.h) is the same rewrite for a
 * sketch: nothing of it is linked unless a menu or the sketch uses it. */
#include <stdint.h>

#include "ch32rv_option.h"
#include "internal/ch32rv_registers.h"

#define FLASH_KEYR   CH32RV_REG32(CH32RV_FLASH_BASE + 0x04u)
#define FLASH_OBKEYR CH32RV_REG32(CH32RV_FLASH_BASE + 0x08u)
#define FLASH_STATR  CH32RV_REG32(CH32RV_FLASH_BASE + 0x0Cu)
#define FLASH_CTLR   CH32RV_REG32(CH32RV_FLASH_BASE + 0x10u)
#define FLASH_OBR    CH32RV_REG32(CH32RV_FLASH_BASE + 0x1Cu)
#define FLASH_ADDR   CH32RV_REG32(CH32RV_FLASH_BASE + 0x14u)
#define FLASH_MODEKEYR CH32RV_REG32(CH32RV_FLASH_BASE + 0x24u)

#define KEY1     0x45670123u
#define KEY2     0xCDEF89ABu
#define CR_OPTPG 0x10u
#define CR_OPTER 0x20u
#define CR_STRT  0x40u
#define CR_LOCK  0x80u
#define CR_FLOCK    0x8000u
#define CR_PAGE_PG  0x10000u
#define CR_BUF_LOAD 0x40000u
#define CR_BUF_RST  0x80000u
#define SR_BSY   0x01u
#define OBR_RDPRT 0x02u

#define OPTION_BYTES ((volatile uint16_t *)CH32RV_OPTION_BYTES_ADDR)

static void stop(void)
{
    for (;;) {
    }
}

static void wait_ready(void)
{
    while (FLASH_STATR & SR_BSY) {
    }
}

/* USER as loaded at reset. */
static uint32_t loaded_user(void)
{
    return FLASH_OBR >> 2 & 0xFFu;
}

/* 0: nothing to do; 1: rewrite; -1: it cannot be set (the option bytes
 * already hold it, or the flash is read-protected). */
static int needs(uint32_t value, uint32_t mask)
{
    if (((loaded_user() ^ value) & mask) == 0) {
        return 0;
    }
    if (((OPTION_BYTES[1] ^ value) & mask) == 0 || (FLASH_OBR & OBR_RDPRT)) {
        return -1;
    }
    return 1;
}

/* Erase the option bytes and write the eight halfwords `v` back. */
static void program(const uint16_t v[8])
{
    volatile uint16_t *const ob = OPTION_BYTES;
    FLASH_KEYR = KEY1;
    FLASH_KEYR = KEY2;
    FLASH_OBKEYR = KEY1;
    FLASH_OBKEYR = KEY2;
    wait_ready();
    FLASH_CTLR |= CR_OPTER;
    FLASH_CTLR |= CR_STRT;
    __asm__ volatile("fence rw, rw" ::: "memory");
    wait_ready();
    FLASH_CTLR &= ~CR_OPTER;
#if defined(CH32RV_SERIES_CH32M030)
    /* CH32M030 keeps an ECC per word and takes the option bytes as one fast
     * page program of their 16 bytes, two words per buffer load (the EVT's
     * FLASH_OptionBytePR()); a halfword written alone corrupts its word. */
    FLASH_MODEKEYR = KEY1;
    FLASH_MODEKEYR = KEY2;
    volatile uint32_t *const obw = (volatile uint32_t *)CH32RV_OPTION_BYTES_ADDR;
    FLASH_CTLR |= CR_PAGE_PG;
    FLASH_CTLR |= CR_BUF_RST;
    wait_ready();
    for (int i = 0; i < 4; i += 2) {
        obw[i] = v[2 * i] | (uint32_t)v[2 * i + 1] << 16;
        obw[i + 1] = v[2 * i + 2] | (uint32_t)v[2 * i + 3] << 16;
        FLASH_CTLR |= CR_BUF_LOAD;
        wait_ready();
    }
    FLASH_ADDR = CH32RV_OPTION_BYTES_ADDR;
    FLASH_CTLR |= CR_STRT;
    wait_ready();
    FLASH_CTLR &= ~CR_PAGE_PG;
    FLASH_CTLR |= CR_FLOCK | CR_LOCK;
#else
    FLASH_CTLR |= CR_OPTPG;
    /* OPTPG set before the first halfword goes out: without this the V5F
     * (H41x) lets the store to RDPR pass the one to CTLR, RDPR is left erased
     * and the chip comes up read-protected (the rest are written) */
    __asm__ volatile("fence rw, rw" ::: "memory");
    for (int i = 0; i < 8; i++) {
        ob[i] = v[i];
        /* the store out before the busy flag is read: the V5F (H41x) may hold
         * it back, and a read of STATR that passes it sees an idle flash
         * (the EVT's FLASH_UserOptionByteConfig() fences here under Core_V5F) */
        __asm__ volatile("fence rw, rw" ::: "memory");
        wait_ready();
    }
    FLASH_CTLR &= ~CR_OPTPG;
    FLASH_CTLR |= CR_LOCK;
#endif
}

/* The option bytes as they are now. */
static void read_all(uint16_t v[8])
{
    volatile uint16_t *const ob = OPTION_BYTES;
    for (int i = 0; i < 8; i++) {
        v[i] = ob[i];
    }
}

/* Erase the option bytes, write them back with USER's `mask` bits set to
 * `value`, and reset. Does not return. */
static void rewrite(uint32_t value, uint32_t mask)
{
    uint16_t v[8];
    read_all(v);
    const uint32_t user = ((v[1] & 0xFFu) & ~mask) | value;
    v[1] = (uint16_t)(user | (~user & 0xFFu) << 8);
    program(v);
    CH32RV_SYSTEM_RESET(); /* the option bytes load at the reset */
    stop();
}

uint32_t ch32rv_option_user(void)
{
    return loaded_user();
}

uint8_t ch32rv_option_data(uint8_t index)
{
    return index < 2u ? (uint8_t)OPTION_BYTES[2u + index] : 0xFFu;
}

bool ch32rv_option_data_set(uint8_t index, uint8_t value)
{
    if (index >= 2u || (FLASH_OBR & OBR_RDPRT)) {
        return false;
    }
    if (ch32rv_option_data(index) == value) {
        return true;
    }
    uint16_t v[8];
    read_all(v);
    v[2u + index] = (uint16_t)(value | (uint16_t)(~value & 0xFFu) << 8);
    program(v);
    return true;
}

bool ch32rv_option_user_set(uint32_t value, uint32_t mask)
{
    value &= mask & 0xFFu;
    const int n = needs(value, mask & 0xFFu);
    if (n > 0) {
        rewrite(value, mask & 0xFFu);
    }
    return n == 0;
}

#if defined(CH32RV_RAMSPLIT_USER)
__attribute__((used, noinline)) void ch32rv_ramsplit_check(void)
{
    const int n = needs(CH32RV_RAMSPLIT_USER, CH32RV_RAMSPLIT_MASK);
    if (n < 0) {
        stop();
    }
    if (n > 0) {
        rewrite(CH32RV_RAMSPLIT_USER, CH32RV_RAMSPLIT_MASK);
    }
}
#endif

#if defined(CH32RV_RSTPIN_USER)
__attribute__((used, noinline)) void ch32rv_rstpin_check(void)
{
    if (needs(CH32RV_RSTPIN_USER, CH32RV_RSTPIN_MASK) > 0) {
        rewrite(CH32RV_RSTPIN_USER, CH32RV_RSTPIN_MASK);
    }
}
#endif

#if defined(CH32RV_IWDG_USER)
__attribute__((used, noinline)) void ch32rv_iwdg_check(void)
{
    if (needs(CH32RV_IWDG_USER, CH32RV_IWDG_MASK) > 0) {
        rewrite(CH32RV_IWDG_USER, CH32RV_IWDG_MASK);
    }
}
#endif
