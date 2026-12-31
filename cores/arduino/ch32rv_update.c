/* See ch32rv_update.h. */
#include "internal/ch32rv_update.h"

#include "ch32rv_crc.h"
#ifdef CH32RV_UPDATE_LOADER
#include "internal/ch32rv_update_layout.h"
#define SKIP CH32RV_LD_HEAD         /* an image starts with the loader: that part is passed over */
#else
#define SKIP 0u
#endif
#include "ch32rv_flash.h"
#include "internal/ch32rv_flash_pages.h"
#include "internal/ch32rv_registers.h"
#include "internal/ch32rv_irq.h"

#define PAGE CH32RV_FLASH_WRITE_SIZE
#define UNIT CH32RV_FLASH_UNIT_SIZE
/* The flash at its own address: 0x0 shows the system flash when the BOOT area started us. */
#define FLASH_AT(offset) ((const volatile uint32_t *)(uintptr_t)(0x08000000u + (offset)))

extern uint8_t _ch32rv_image_end[], _ch32rv_flash_origin[];
/* The sketch that is running: its length in flash (without the loader), as the loader's records name one. */
static uint32_t running_length(void) { return (uint32_t)(_ch32rv_image_end - _ch32rv_flash_origin); }
#ifdef CH32RV_UPDATE_LOADER
static bool keep_previous = true;

static uint32_t rec_sum(const struct ch32rv_ld_record *r)
{
    return ~(r->magic + r->op + r->phase + r->len + r->crc + r->oldlen + r->oldcrc + r->keep);
}
static bool rec_ok(const struct ch32rv_ld_record *r) { return r->magic == CH32RV_LD_MAGIC && r->check == rec_sum(r); }
static const struct ch32rv_ld_record *rec_at(uint32_t offset) { return (const struct ch32rv_ld_record *)FLASH_AT(offset); }

static uint32_t running_crc(void)
{
    static uint32_t crc;
    static bool known;
    if (!known) {
        crc = ch32rv_crc32((const void *)FLASH_AT(CH32RV_LD_APP), running_length());
        known = true;
    }
    return crc;
}
/* The sketch's record, when it is about the running sketch (not one written over a probe since). What was
 * received may be longer than the sketch (a UF2's last block, a drive's sectors): the record's own length is
 * what its CRC is over. */
static bool running_record(struct ch32rv_ld_record *a)
{
    static uint32_t len, crc;
    *a = *rec_at(CH32RV_LD_APPREC);
    if (!rec_ok(a) || a->len < running_length() || a->len > CH32RV_LD_AREA) {
        return false;
    }
    if (len != a->len) {
        crc = a->len == running_length() ? running_crc() : ch32rv_crc32((const void *)FLASH_AT(CH32RV_LD_APP), a->len);
        len = a->len;
    }
    return a->crc == crc;
}
#endif

static struct {
    uint32_t base;          /* the staging area's flash offset */
    uint32_t size;
    uint32_t progress;
    uint32_t erased_to;     /* erased from the image's start up to here */
    uint32_t crc;
    uint32_t length;        /* the accepted image's */
#ifdef CH32RV_UPDATE_LOADER
    uint32_t skip;          /* the loader's part of the stream still to pass over */
    uint32_t whole;         /* the CRC of all that was given, that part included */
    bool layout_bad;
#endif
    uint16_t fill;          /* bytes in page */
    uint8_t error;
    bool running, random, pending;
    uint32_t page[PAGE / 4u];
} u;

static bool fail(uint8_t error)
{
    u.error = error;
    u.running = false;
    return false;
}

static bool same(uint32_t offset, const uint32_t *page)
{
    const volatile uint32_t *f = FLASH_AT(offset);
    for (uint32_t i = 0; i < PAGE / 4u; i++) {
        if (f[i] != page[i]) {
            return false;
        }
    }
    return true;
}

static bool blank(uint32_t offset)
{
    const volatile uint32_t *f = FLASH_AT(offset);
    for (uint32_t i = 0; i < PAGE / 4u; i++) {
        if (f[i] != CH32RV_FLASH_ERASED_WORD) {
            return false;
        }
    }
    return true;
}

static void copy_in(const uint8_t *from, uint32_t at, uint32_t n)
{
    uint8_t *page = (uint8_t *)u.page;
    for (uint32_t i = 0; i < n; i++) {
        page[at + i] = from[i];
    }
}

/* Program u.page at `offset` of the image, erasing ahead, and read it back. */
static bool put_page(uint32_t offset)
{
    while (u.erased_to < offset + PAGE) {
        if (!ch32rv_flash_erase_unit(CH32RV_FLASH_CODE_START + u.base + u.erased_to)) {
            return fail(CH32RV_UPDATE_ERASE);
        }
        u.erased_to += UNIT;
    }
    if (!ch32rv_flash_program_page(CH32RV_FLASH_CODE_START + u.base + offset, u.page) || !same(u.base + offset, u.page)) {
        return fail(CH32RV_UPDATE_WRITE);
    }
    if (offset == 0) {
        if (!ch32rv_flash_image_plausible(u.page[0], u.size)) {
            return fail(CH32RV_UPDATE_MAGIC_BYTE);
        }
        if (u.page[4] > u.size) {               /* the image's own length: more than is to come */
            return fail(CH32RV_UPDATE_SIZE);
        }
    }
    return true;
}

bool ch32rv_update_begin(uint32_t size, bool random)
{
    u.pending = false;
    u.running = false;
    u.error = CH32RV_UPDATE_OK;
    const uint32_t room = ch32rv_flash_staging_size();
    if (size != CH32RV_UPDATE_SIZE_UNKNOWN && size > SKIP) {
        size -= SKIP;
    }
    if (!room) {
        return fail(CH32RV_UPDATE_NO_SPACE);
    }
    if (size == CH32RV_UPDATE_SIZE_UNKNOWN && !random) {
        size = room;
    }
    if (!size || size == CH32RV_UPDATE_SIZE_UNKNOWN) {
        return fail(CH32RV_UPDATE_SIZE);
    }
    if (size > room) {
        return fail(CH32RV_UPDATE_SPACE);
    }
    u.base = ch32rv_flash_staging_offset();
    u.size = size;
    u.progress = 0;
    u.erased_to = 0;
    u.fill = 0;
    u.crc = CH32RV_CRC32_INIT;
#ifdef CH32RV_UPDATE_LOADER
    u.whole = CH32RV_CRC32_INIT;
    u.skip = SKIP;
    u.layout_bad = false;
#endif
    u.random = random;
    if (random) {
        /* Out-of-order pieces cannot erase around themselves: all of it now. */
        const uint32_t span = (size + UNIT - 1u) & ~(UNIT - 1u);
        for (; u.erased_to < span; u.erased_to += UNIT) {
#ifdef CH32RV_IWDG_BASE
            CH32RV_IWDG_CTLR = CH32RV_IWDG_KEY_FEED;    /* the sketch cannot feed from inside this call */
#endif
            if (!ch32rv_flash_erase_unit(CH32RV_FLASH_CODE_START + u.base + u.erased_to)) {
                return fail(CH32RV_UPDATE_ERASE);
            }
        }
    }
    u.running = true;
    return true;
}

bool ch32rv_update_write(const void *data, uint32_t len)
{
    if (!u.running || u.random) {
        return false;
    }
    if (len > u.size - u.progress) {
        return fail(CH32RV_UPDATE_SPACE);
    }
    const uint8_t *src = (const uint8_t *)data;
#ifdef CH32RV_UPDATE_LOADER
    u.whole = ch32rv_crc32_update(u.whole, src, len);
    while (u.skip && len) {                 /* the loader's part: only its layout is looked at */
        const uint32_t at = SKIP - u.skip;
        if (at >= 0x20u && at < 0x40u && *src != ((const volatile uint8_t *)0x08000000u)[CH32RV_LD_BASE + at]) {
            u.layout_bad = true;            /* linked for another layout than the loader here has */
        }
        src++; len--; u.skip--;
    }
    if (u.layout_bad) {
        return fail(CH32RV_UPDATE_MAGIC_BYTE);
    }
#endif
    u.crc = ch32rv_crc32_update(u.crc, src, len);
    for (uint32_t done = 0; done < len;) {
        uint32_t n = PAGE - u.fill;
        if (n > len - done) {
            n = len - done;
        }
        copy_in(src + done, u.fill, n);
        u.fill = (uint16_t)(u.fill + n);
        done += n;
        u.progress += n;
        if (u.fill == PAGE) {
            if (!put_page(u.progress - PAGE)) {
                return false;
            }
            u.fill = 0;
        }
    }
    return true;
}

bool ch32rv_update_write_at(uint32_t offset, const void *data, uint32_t len)
{
    if (!u.running || !u.random) {
        return false;
    }
    if ((offset | len) & (PAGE - 1u)) {
        return fail(CH32RV_UPDATE_BAD_ARGUMENT);
    }
#ifdef CH32RV_UPDATE_LOADER
    if (offset < SKIP) {
        return true;                        /* the loader's part */
    }
    offset -= SKIP;
#endif
    if (offset + len > u.size || offset + len < offset) {
        return fail(CH32RV_UPDATE_SPACE);
    }
    const uint8_t *src = (const uint8_t *)data;
    for (uint32_t done = 0; done < len; done += PAGE) {
        const uint32_t at = offset + done;
        copy_in(src + done, 0, PAGE);
        if (!blank(u.base + at)) {
            if (!same(u.base + at, u.page)) {       /* not just the same piece again */
                return fail(CH32RV_UPDATE_WRITE);
            }
            continue;
        }
        if (!put_page(at)) {
            return false;
        }
        u.progress += PAGE;
    }
    return true;
}

bool ch32rv_update_end(bool even_if_remaining)
{
    if (!u.running) {
        return false;
    }
    if (!u.random && u.progress != u.size) {
        if (!even_if_remaining || !u.progress) {
            return fail(CH32RV_UPDATE_ABORT);
        }
        u.size = u.progress;
    }
    if (!u.random && u.fill) {
        uint8_t *page = (uint8_t *)u.page;
        for (uint32_t i = u.fill; i < PAGE; i++) {
            page[i] = 0xFF;
        }
        if (!put_page(u.progress - u.fill)) {
            return false;
        }
        u.fill = 0;
    }
    u.running = false;
    if (!ch32rv_flash_image_plausible(FLASH_AT(u.base)[0], u.size)) {
        return fail(CH32RV_UPDATE_MAGIC_BYTE);
    }
    if (FLASH_AT(u.base)[4] > u.size) {         /* cut short */
        return fail(CH32RV_UPDATE_SIZE);
    }
    /* What is in the flash is what was given, all of it in its place. */
    const uint32_t staged = ch32rv_crc32((const void *)FLASH_AT(u.base), u.size);
    if (!u.random && staged != u.crc) {
        return fail(CH32RV_UPDATE_VERIFY);
    }
    u.crc = staged;
    u.length = u.size;
    u.pending = true;
    return true;
}

void ch32rv_update_abort(void)
{
    u.pending = false;
    fail(CH32RV_UPDATE_ABORT);
}

uint8_t ch32rv_update_error(void)
{
    return u.error;
}

void ch32rv_update_clear_error(void)
{
    u.error = CH32RV_UPDATE_OK;
}

bool ch32rv_update_running(void)
{
    return u.running;
}

uint32_t ch32rv_update_size(void)
{
    return u.size;
}

uint32_t ch32rv_update_progress(void)
{
#ifdef CH32RV_UPDATE_LOADER
    return u.progress + (SKIP - u.skip);     /* of what was given: the loader's part counts */
#endif
    return u.progress;
}

bool ch32rv_update_pending(void)
{
    return u.pending;
}

void ch32rv_update_cancel_pending(void)
{
    u.pending = false;
}

uint32_t ch32rv_update_crc32(void)
{
#ifdef CH32RV_UPDATE_LOADER
    return u.random ? u.crc : u.whole;
#else
    return u.crc;
#endif
}

void ch32rv_update_restart(void)
{
    /* The core's global interrupt switch: the sketch runs in U mode on most
     * QingKe cores, where mstatus is an illegal instruction (mcause 2 at this
     * very line on CH32V205, 2026-11-17: the first DFU install never reset). */
    ch32rv_irq_disable_all();
    if (u.pending) {
#ifdef CH32RV_UPDATE_LOADER
        /* The loader installs it: the work is a record, and what is running now is named in it, so a sketch
         * written over this one before the loader runs (a probe) is not replaced. */
        struct ch32rv_ld_record r = {CH32RV_LD_MAGIC, CH32RV_LD_OP_INSTALL, 0, u.length, u.crc, running_length(),
                                     running_crc(), keep_previous, 0};
        r.check = rec_sum(&r);
        ch32rv_flash_write_unit_len(0x08000000u + CH32RV_LD_JOURNAL, &r, sizeof r);
#else
        ch32rv_flash_install(u.base, u.length);
#endif
    }
    for (;;) {
        CH32RV_SYSTEM_RESET();
    }
}

uint32_t ch32rv_update_capacity(void)
{
    const uint32_t room = ch32rv_flash_staging_size();
    return room ? room + SKIP : 0;
}

uint32_t ch32rv_update_image_start(void)
{
    return SKIP;
}

uint32_t ch32rv_update_sketch_limit(void)
{
#ifdef CH32RV_UPDATE_LOADER
    return CH32RV_LD_AREA;
#else
    return 0;
#endif
}

uint32_t ch32rv_update_running_length(void)
{
    return running_length();
}

uint32_t ch32rv_update_running_crc32(void)
{
#ifdef CH32RV_UPDATE_LOADER
    return running_crc();
#else
    static uint32_t crc;
    static bool known;
    if (!known) {
        crc = ch32rv_crc32(_ch32rv_flash_origin, running_length());
        known = true;
    }
    return crc;
#endif
}

uint8_t ch32rv_update_state(void)
{
#ifdef CH32RV_UPDATE_LOADER
    struct ch32rv_ld_record a;
    if (running_record(&a)) {
        return a.phase == CH32RV_LD_CONFIRMED ? CH32RV_UPDATE_STATE_CONFIRMED : CH32RV_UPDATE_STATE_TRIAL;
    }
#endif
    return CH32RV_UPDATE_STATE_PLAIN;
}

bool ch32rv_update_can_rollback(void)
{
#ifdef CH32RV_UPDATE_LOADER
    /* Only from a sketch the loader installed: after an upload by a probe the
     * sketch kept before belongs to another one. */
    struct ch32rv_ld_record a;
    return rec_ok(rec_at(CH32RV_LD_BDESC)) && running_record(&a);
#else
    return false;
#endif
}

void ch32rv_update_keep_previous(bool keep)
{
#ifdef CH32RV_UPDATE_LOADER
    keep_previous = keep;
#else
    (void)keep;
#endif
}

#ifdef CH32RV_UPDATE_LOADER
static void set_phase(struct ch32rv_ld_record *a, uint32_t phase)
{
    const bool watched = a->phase == CH32RV_LD_TRIAL_WATCH;
    a->phase = phase;
    a->check = rec_sum(a);
    ch32rv_flash_write_unit_len(0x08000000u + CH32RV_LD_APPREC, a, sizeof *a);
    if (watched) {
        ch32rv_irq_disable_all();
        for (;;) {
            CH32RV_SYSTEM_RESET();              /* the only way to stop the loader's watchdog */
        }
    }
}
#endif

void ch32rv_update_confirm(void)
{
#ifdef CH32RV_UPDATE_LOADER
    /* Every start comes here (main.cpp): the record's words alone say whether there is anything to do. */
    const struct ch32rv_ld_record *now = rec_at(CH32RV_LD_APPREC);
    struct ch32rv_ld_record a;
    if (rec_ok(now) && now->phase != CH32RV_LD_CONFIRMED && running_record(&a)) {
        set_phase(&a, CH32RV_LD_CONFIRMED);
    }
#endif
}

void ch32rv_update_reached(void)
{
#ifdef CH32RV_UPDATE_LOADER
    const struct ch32rv_ld_record *now = rec_at(CH32RV_LD_APPREC);
    struct ch32rv_ld_record a;
    if (rec_ok(now) && now->phase == CH32RV_LD_TRIAL_WATCH && running_record(&a)) {
        set_phase(&a, CH32RV_LD_TRIAL_REACHED);
    }
#endif
}

bool ch32rv_update_rollback(void)
{
#ifdef CH32RV_UPDATE_LOADER
    if (!ch32rv_update_can_rollback()) {
        return false;
    }
    struct ch32rv_ld_record r = {CH32RV_LD_MAGIC, CH32RV_LD_OP_ROLLBACK, 0, 0, 0, 0, 0, 0, 0};
    r.check = rec_sum(&r);
    ch32rv_irq_disable_all();
    ch32rv_flash_write_unit_len(0x08000000u + CH32RV_LD_JOURNAL, &r, sizeof r);
    for (;;) {
        CH32RV_SYSTEM_RESET();
    }
#else
    return false;
#endif
}
