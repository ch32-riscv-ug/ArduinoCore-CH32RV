/* Update loader: installs a staged sketch, keeps the one before, and goes back to it when the new one is not
 * confirmed. One source for every series: the flash steps are the core's (internal/ch32rv_flash_ops.h). Runs from
 * RAM (start.S copies it there). The layout is the table at 0x20 that the sketch's link fills in (ld_layout.h). */
#include <stdint.h>
#include <stdbool.h>
#define CH32RV_FLASH_OP static inline __attribute__((always_inline))
#define CH32RV_FLASH_OP_INLINE static inline __attribute__((always_inline))
#include "internal/ch32rv_flash_ops.h"
static const volatile uint32_t *ld_tab;      /* the table in this loader's own page */
#define CH32RV_LD_TAB ld_tab
#include "internal/ch32rv_update_layout.h"

#define UNIT CH32RV_FLASH_UNIT_SIZE
#define PAGE CH32RV_FLASH_WRITE_SIZE

/* A watchdog that runs from power-on (the option byte) would cut the work short. */
#ifdef CH32RV_IWDG_BASE
#define FEED() (CH32RV_IWDG_CTLR = CH32RV_IWDG_KEY_FEED)
#else
#define FEED() ((void)0)
#endif

#define WATCH_MS 8000u      /* a sketch's start up to setup(): clocks and global constructors */

static const volatile uint32_t *at(uint32_t off) { return (const volatile uint32_t *)(FLASH_MEM + off); }

static bool same(uint32_t to, const volatile uint32_t *w)
{
    const volatile uint32_t *d = at(to);
    for (uint32_t i = 0; i < UNIT / 4u; i++) {
        if (d[i] != w[i]) {
            return false;
        }
    }
    return true;
}

/* One unit into place from `w` (flash or RAM). Nothing when it already holds it: a copy that was cut short
 * passes over what is done. */
static bool put(uint32_t to, const volatile uint32_t *w)
{
    FEED();
    if (same(to, w)) {
        return true;
    }
    for (int t = 0; t < 3; t++) {
        bool ok = erase_one(FLASH_MEM + to);
        for (uint32_t p = 0; ok && p < UNIT; p += PAGE) {
            uint32_t b[PAGE / 4u];
            for (uint32_t i = 0; i < PAGE / 4u; i++) {
                b[i] = w[p / 4u + i];
            }
            ok = write_one(FLASH_MEM + to + p, (const uint8_t *)b, true);
        }
        if (ok && same(to, w)) {
            return true;
        }
    }
    return false;
}

static uint32_t units(uint32_t n) { return (n + UNIT - 1u) & ~(UNIT - 1u); }

static bool copy(uint32_t to, uint32_t from, uint32_t len)
{
    for (uint32_t a = 0; a < units(len); a += UNIT) {
        if (!put(to + a, at(from + a))) {
            return false;
        }
    }
    return true;
}

/* CRC-32/MPEG-2, as ch32rv_crc32() */
static uint32_t tab[256];
static void crc_init(void)
{
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i << 24;
        for (int k = 0; k < 8; k++) {
            c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1;
        }
        tab[i] = c;
    }
}
static uint32_t crc(uint32_t off, uint32_t len)
{
    uint32_t c = 0xFFFFFFFFu;
    const volatile uint8_t *p = (const volatile uint8_t *)(FLASH_MEM + off);
    while (len--) {
        c = (c << 8) ^ tab[(c >> 24) ^ *p++];
        if (!(len & 0xFFFu)) {
            FEED();
        }
    }
    return c;
}
static bool holds(uint32_t off, uint32_t len, uint32_t c) { return len <= CH32RV_LD_AREA && crc(off, len) == c; }

static uint32_t sum(const struct ch32rv_ld_record *r) { return ~(r->magic + r->op + r->phase + r->len + r->crc + r->oldlen + r->oldcrc + r->keep); }
static bool valid(const struct ch32rv_ld_record *r) { return r->magic == CH32RV_LD_MAGIC && r->check == sum(r); }
static struct ch32rv_ld_record get(uint32_t off)
{
    struct ch32rv_ld_record r;
    const volatile uint32_t *s = at(off);
    uint32_t *d = (uint32_t *)&r;
    for (uint32_t i = 0; i < sizeof r / 4u; i++) {
        d[i] = s[i];
    }
    return r;
}
/* A record's unit: the record, or none (0 clears it). */
static uint32_t rbuf[UNIT / 4u];
static void record(uint32_t off, const struct ch32rv_ld_record *r)
{
    for (uint32_t i = 0; i < UNIT / 4u; i++) {
        rbuf[i] = 0xFFFFFFFFu;
    }
    if (r) {
        struct ch32rv_ld_record x = *r;
        x.check = sum(&x);
        const uint32_t *s = (const uint32_t *)&x;
        for (uint32_t i = 0; i < sizeof x / 4u; i++) {
            rbuf[i] = s[i];
        }
    }
    put(off, rbuf);
}
static struct ch32rv_ld_record about(uint32_t len, uint32_t c, uint32_t state)
{
    const struct ch32rv_ld_record r = {CH32RV_LD_MAGIC, 0, state, len, c, 0, 0, 0, 0};
    return r;
}

/* The kept sketch back into place. NONE: there is none, and nothing was touched. */
enum { NONE, DONE, BROKEN };
static int go_back(void)
{
    const struct ch32rv_ld_record b = get(CH32RV_LD_BDESC);
    if (!valid(&b) || !holds(CH32RV_LD_BACKUP, b.len, b.crc)) {
        return NONE;
    }
    if (!copy(CH32RV_LD_APP, CH32RV_LD_BACKUP, b.len) || !holds(CH32RV_LD_APP, b.len, b.crc)) {
        return BROKEN;
    }
    const struct ch32rv_ld_record a = about(b.len, b.crc, CH32RV_LD_CONFIRMED);
    record(CH32RV_LD_APPREC, &a);
    record(CH32RV_LD_BDESC, 0);                    /* it is the running one now: nothing to go back to */
    return DONE;
}

__attribute__((noreturn)) static void again(void)
{
    for (;;) {
        CH32RV_SYSTEM_RESET();
    }
}

void loader(const volatile uint32_t *tab)
{
    ld_tab = tab;
#if defined(CH32RV_CLOCK_FPRE_MASK) && CH32RV_CLOCK_FPRE_MASK
    /* CH32H41x: with HCLK undivided, as a reset leaves it, a store into a page being programmed never
     * completes. The divider the core runs with. */
    CH32RV_RCC_CFGR0 = (CH32RV_RCC_CFGR0 & ~CH32RV_CLOCK_FPRE_MASK) | CH32RV_CLOCK_FPRE_VALUE;
#endif
    struct ch32rv_ld_record j = get(CH32RV_LD_JOURNAL), a = get(CH32RV_LD_APPREC);
    const bool trial = !valid(&j) && valid(&a) && a.phase != CH32RV_LD_CONFIRMED;
    if (valid(&j) || trial) {
        /* Flash work: from a whole reset only. A debugger's reset leaves the flash controller as it was, and one
         * that came while the flash was being read left CH32H417's page program hanging. One system reset first,
         * marked in RAM. */
        static volatile uint32_t clean __attribute__((section(".noinit")));
        if (clean != 0x434C4E31u) {
            clean = 0x434C4E31u;
            again();
        }
        clean = 0;
        unlock();
        crc_init();
    }
    if (trial && (a.phase == CH32RV_LD_TRIAL_BOOTED || a.phase == CH32RV_LD_TRIAL_WATCH)) {      /* it started once and was never confirmed */
        if (holds(CH32RV_LD_APP, a.len, a.crc)) {
            j = about(0, 0, 0);
            j.op = CH32RV_LD_OP_ROLLBACK;
            record(CH32RV_LD_JOURNAL, &j);
            j = get(CH32RV_LD_JOURNAL);
        } else {
            record(CH32RV_LD_APPREC, 0);           /* not the sketch the record is about (written over a probe since): it stays */
        }
    }
    if (valid(&j)) {
        int end = DONE;                     /* BROKEN: the sketch's place does not hold a whole sketch */
        if (j.op == CH32RV_LD_OP_INSTALL) {
            /* Asked by a sketch that is not the one in place any more (a probe wrote another before the loader
             * ran): the one in place stays. */
            const bool stale = j.phase == 0 && !holds(CH32RV_LD_APP, j.oldlen, j.oldcrc);
            const bool staged = !stale && holds(CH32RV_LD_STAGE, j.len, j.crc);
            if (staged && j.phase == 0) {
                record(CH32RV_LD_BDESC, 0);        /* no kept sketch while it is written, and none when it is not asked for */
                if (j.keep && copy(CH32RV_LD_BACKUP, CH32RV_LD_APP, j.oldlen) && holds(CH32RV_LD_BACKUP, j.oldlen, j.oldcrc)) {
                    const struct ch32rv_ld_record b = about(j.oldlen, j.oldcrc, 0);
                    record(CH32RV_LD_BDESC, &b);
                }
                j.phase = 1;
                record(CH32RV_LD_JOURNAL, &j);
            }
            if (j.phase == 1) {             /* the sketch's place is being written, or was */
                record(CH32RV_LD_APPREC, 0);
                if (staged && copy(CH32RV_LD_APP, CH32RV_LD_STAGE, j.len) && holds(CH32RV_LD_APP, j.len, j.crc)) {
                    const struct ch32rv_ld_record b = get(CH32RV_LD_BDESC);
                    a = about(j.len, j.crc, valid(&b) ? CH32RV_LD_TRIAL_NEW : CH32RV_LD_CONFIRMED);
                    record(CH32RV_LD_APPREC, &a);
                } else if (go_back() != DONE) {
                    end = BROKEN;
                }
            }
        } else if (j.op == CH32RV_LD_OP_ROLLBACK) {
            end = go_back();
            if (end == NONE) {
                record(CH32RV_LD_APPREC, 0);       /* nothing to go back to: the one in place stays, as a plain sketch */
            }
        }
        if (end == BROKEN) {
            again();                        /* the journal stays: the same work again */
        }
        record(CH32RV_LD_JOURNAL, 0);
        a = get(CH32RV_LD_APPREC);
    }
    bool watch = false;
    if (valid(&a) && (a.phase == CH32RV_LD_TRIAL_NEW || a.phase == CH32RV_LD_TRIAL_REACHED)) {
        /* This start is its one try: the first up to setup(), under a watchdog, for a sketch that never gets
         * there; the core restarts it there, and this one is without. */
        watch = a.phase == CH32RV_LD_TRIAL_NEW && *at(CH32RV_LD_APP + CH32RV_LD_IMAGE_LENGTH) != 0;
        a.phase = watch ? CH32RV_LD_TRIAL_WATCH : CH32RV_LD_TRIAL_BOOTED;
        record(CH32RV_LD_APPREC, &a);
    }
    lock();
    if (watch) {
        CH32RV_IWDG_CTLR = CH32RV_IWDG_KEY_UNLOCK;
        for (uint32_t n = 100000u; (CH32RV_IWDG_STATR & 3u) && n; n--) {
        }
        CH32RV_IWDG_PSCR = 6;                      /* LSI / 256 */
        CH32RV_IWDG_RLDR = WATCH_MS * (CH32RV_LSI_HZ / 1000u) / 256u;
        CH32RV_IWDG_CTLR = CH32RV_IWDG_KEY_FEED;
        CH32RV_IWDG_CTLR = CH32RV_IWDG_KEY_START;
    }
    ((void (*)(void))(CH32RV_LD_APP))();
    __builtin_unreachable();
}

void *memcpy(void *d, const void *s, unsigned n) { char *a = d; const char *b = s; while (n--) { *a++ = *b++; } return d; }
void *memset(void *d, int c, unsigned n) { char *a = d; while (n--) { *a++ = (char)c; } return d; }
