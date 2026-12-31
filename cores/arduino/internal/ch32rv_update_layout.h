/* Remote Update: where the loader, the sketch, a received sketch and the one kept from before are, and the records
 * the loader works from. Shared by the core (ch32rv_update.c) and the loader (bootloaders/update-loader).
 *
 * The layout is a table of flash offsets in the loader's own page, 0x20 from its start, filled when the sketch
 * that carries the loader is linked (ch32rv_update_loader.S): the loader that is installed and every sketch that
 * runs behind it read the same words. Three areas of one size (the sketch's, with its CH32RV_FLASH_STORE at its
 * end; the received one; the kept one) and three records, one erase unit each, at the end of the flash. */
#ifndef CH32RV_UPDATE_LAYOUT_H
#define CH32RV_UPDATE_LAYOUT_H

#include <stdint.h>

#ifndef CH32RV_LD_TAB       /* the sketch's side: the loader is where this link put it */
extern uint8_t _ch32rv_ld_base[];
#define CH32RV_LD_TAB ((const volatile uint32_t *)(0x08000000u + (uintptr_t)_ch32rv_ld_base + 0x20u))
#endif
#define CH32RV_LD_APP     (CH32RV_LD_TAB[0])   /* the sketch starts here; the loader is before it */
#define CH32RV_LD_APPREC  (CH32RV_LD_TAB[1])   /* record: what the sketch's area holds, and its state */
#define CH32RV_LD_BDESC   (CH32RV_LD_TAB[2])   /* record: what the kept area holds */
#define CH32RV_LD_JOURNAL (CH32RV_LD_TAB[3])   /* record: the work asked of the loader */
#define CH32RV_LD_STAGE   (CH32RV_LD_TAB[4])   /* a received sketch */
#define CH32RV_LD_BACKUP  (CH32RV_LD_TAB[5])   /* the sketch before the last update */
#define CH32RV_LD_AREA    (CH32RV_LD_TAB[6])   /* the size of each of the three */
#define CH32RV_LD_BASE    (CH32RV_LD_TAB[7])   /* the loader itself: 0, or behind another bootloader (App Start) */
/* An image file starts with the loader: this much comes before the sketch. */
#define CH32RV_LD_HEAD    (CH32RV_LD_APP - CH32RV_LD_BASE)

#define CH32RV_LD_MAGIC 0x324A4843u   /* "CHJ2" */
/* the journal's op */
#define CH32RV_LD_OP_INSTALL  1u      /* the received sketch into place (len, crc; oldlen and keep: the one to keep) */
#define CH32RV_LD_OP_ROLLBACK 2u      /* the kept sketch back into place */
/* the sketch's record's phase */
#define CH32RV_LD_CONFIRMED    0u
#define CH32RV_LD_TRIAL_BOOTED 1u     /* started once and not confirmed: the next start goes back */
#define CH32RV_LD_TRIAL_NEW    2u     /* installed with one kept, not started yet */
#define CH32RV_LD_TRIAL_WATCH  3u     /* started under the loader's watchdog, setup() not reached: the next start goes back */
#define CH32RV_LD_TRIAL_REACHED 4u    /* setup() reached under the watchdog: one start more, without it */
/* The image's length, at 0x10 of a sketch (crt0_ch32.S). 0 in one built by core 1.0.0 or before: that one does
 * not know WATCH either, and is started without the watchdog. */
#define CH32RV_LD_IMAGE_LENGTH 0x10u

struct ch32rv_ld_record {
    uint32_t magic, op, phase;
    uint32_t len, crc;                /* the sketch the record is about (the journal: the received one) */
    uint32_t oldlen, oldcrc;          /* the journal: the sketch that asked, the one to keep */
    uint32_t keep;                    /* the journal: keep it, to go back to */
    uint32_t check;                   /* ~(the sum of the others) */
};

#endif
