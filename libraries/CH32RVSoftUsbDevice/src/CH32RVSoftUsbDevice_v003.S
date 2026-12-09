/* SerialSoftUSB: low-speed USB in software for CH32V003 and CH32V00x / M007 at 48 MHz, D+ and D- on two pins 0..7 of
 * one port (begin() puts the port, masks and words in ch32rv_su_st) - the receiver, the replies and the HSI trim. The
 * time-critical parts run from RAM (CH32RV_RAMFUNC's .highcode), deciding from flash. The C++ side answers the
 * control requests (CH32RVSoftUsbDevice.cpp) and carries the serial frames (SerialSoftUSB.cpp). Experimental. */
#include "internal/softusb_config.h"
#if (defined(CH32RV_SERIES_CH32V003) || defined(CH32RV_SERIES_CH32V002) || defined(CH32RV_SERIES_CH32V004) || \
     defined(CH32RV_SERIES_CH32V005) || defined(CH32RV_SERIES_CH32V006) || defined(CH32RV_SERIES_CH32V007) || \
     defined(CH32RV_SERIES_CH32M007)) && F_CPU == 48000000L
/* Software USB low speed at 48 MHz.
 *
 * Receive by the edges: on D-'s falling edge (J -> K, the SYNC) time each
 * change of the lines (SysTick) and take the bits from the time since the
 * last, rounded to cells (32 cycles) - a 0 at a change, a 1 for each cell
 * more (NRZI) - the stuffed bits dropped, packed into words (the packet's
 * bytes); SE0 ends the packet. The bit clock is HSI, kept
 * on the host's clock by the keep-alive: its SE0 comes once a millisecond,
 * 48000 cycles apart when HSI is right, and the HSI trim is stepped toward
 * that. CRCs are left to the task (the SW interrupt); the decision a packet
 * needs at once is made from its PID: IN -> the prepared DATA, a STALL or a
 * NAK; SETUP / OUT -> expect the DATA; DATA -> ACK and hand the bytes to the
 * task; ACK -> the DATA we sent is done. Send from the packet's bytes, the
 * NRZI and the stuffed bits made as the cells go out (ch32rv_su_tx). */
    .equ STK,    0xE000F008
    .equ INTFR,  0x40010414         /* EXTI_INTFR: the same on CH32V003 and CH32V00x */
    .equ RCC_CTLR, 0x40021000
    .equ IPSR,   0xE000E200
    .equ IPRR,   0xE000E280
    .equ RAWW,   4               /* words of samples: 128 bits (8 bytes of DATA, stuffed, fit) */

    /* ch32rv_su_st (internal/softusb_internal.h's SuState): offsets */
    .equ ST_ADDR, 0
    .equ ST_IN_RDY, 1               /* EP0's two IN slots: bit n, slot n holds a chunk to send */
    .equ ST_STALL0, 2
    .equ ST_SENT_EP, 3              /* endpoint + 1 whose DATA went out, its ACK awaited; 0 none */
    .equ ST_IN_DONE, 4              /* chunks acknowledged (counts up) */
    .equ ST_EXPECT, 5               /* the token a DATA follows: SETUP 0x2d, OUT 0xe1, 0 none */
    .equ ST_EXPECT_EP, 6
    .equ ST_DPEND, 7                /* a SETUP's DATA in draw for the task */
    .equ ST_TOG, 8                  /* the OUT DATA PID expected next (0xc3 / 0x4b) */
    .equ ST_OH, 9                   /* OUT ring: packets the handler has put (counts on; slot = count & (RING_N - 1)) */
    .equ ST_OT, 10                  /* OUT ring: packets the task has taken (likewise) */
    .equ ST_IN_CUR, 11              /* the IN slot sent next */
    .equ ST_SEQ, 12                 /* SETUPs taken (counts up) */
    .equ ST_DSEQ, 13                /* the number of the SETUP in draw */
    .equ ST_NBAD, 14
    .equ ST_TRIM, 15
    .equ ST_RBITS, 16
    .equ ST_DBITS, 18
    .equ ST_LASTKA, 20
    .equ ST_RESETS, 24
    .equ ST_RAW, 28
    .equ ST_DRAW, 44
    .equ ST_TEOP, 60
    .equ ST_NKA, 64
    .equ ST_NADDR, 66               /* SET_ADDRESS's address, its status's ACK awaited: a token to it is taken as ours */
    .equ ST_RING, 68                /* RING_N slots of 20: raw[4] words, bits (16), the SETUP's number (8) */
    .equ RING_N, CH32RV_SOFTUSB_OUT_SLOTS
    /* the pins, set by begin(): GPIO port base (CFGLR; INDR at +8, BSHR at +0x10), INDR masks, BSHR words, CFGLR */
    .equ ST_PORT, ST_RING + 20 * RING_N
    .equ ST_MDM, ST_PORT + 4        /* D- */
    .equ ST_MBOTH, ST_PORT + 8      /* D+ and D- */
    .equ ST_BJ, ST_PORT + 12        /* J: D- high, D+ low (J ^ K and SE0 are made from MBOTH) */
    .equ ST_CFGIN, ST_PORT + 16     /* the two pins' CFGLR fields as floating inputs (4 in each; the rest made from it) */
    .equ ST_EXTI, ST_MDM            /* D-'s EXTI line bit: the pin's bit (lines follow the pins' bits) */
    .equ ST_EPIN, ST_PORT + 20      /* EP1 / EP2 interrupt IN: the packet to send (its words), 0 none; the ACK clears */
    .equ IN_N, CH32RV_SOFTUSB_IN_SLOTS
#define SU_SECTION .section .highcode,"ax",@progbits
#ifndef TA
#define TA 118
#endif




/* WAITC: wait for the time in t2 to within a cycle (su_waitc). Without it the cells' edges moved by the poll loop's
 * 0..4 cycles, and a hub's transaction translator lost about 3 % of packets (2026-12-02); two cycles more of that
 * and nothing enumerated. A call and a return: the same cycles every time. Uses s0, s1, ra (saved by the caller). */
    .macro WAITC lbl, pre=0
\lbl\()_p:
    lw      s0, 0(t0)               /* t2 holds the time less 8 */
    sub     s0, s0, t2
    bltz    s0, \lbl\()_p
    andi    s0, s0, 7
    slli    s0, s0, 1
    .if \pre
    add     s0, s0, s1              /* s1: this sled, loaded once before the loop */
    .else
    la      s1, \lbl\()_sled
    add     s0, s0, s1
    .endif
    jr      s0
    .align 1
\lbl\()_sled:
    c.nop
    c.nop
    c.nop
    c.nop
    c.nop
    c.nop
    c.nop
    c.nop
    .endm
    SU_SECTION
    .global EXTI7_0_IRQHandler
    .align 2
EXTI7_0_IRQHandler:
    addi    sp, sp, -12             /* s0 and s1 hold the pin masks while the handler runs, tp the run of ones */
    sw      s0, 0(sp)
    sw      s1, 4(sp)
    sw      tp, 8(sp)
    la      a5, ch32rv_su_st
    lw      a0, ST_PORT(a5)
    lw      s0, ST_MDM(a5)
    lw      s1, ST_MBOTH(a5)
    addi    a0, a0, 8               /* INDR */
    lw      t0, 0(a0)
rx_go:                              /* also from a reply that waits for its handshake */
    and     t1, t0, s1
    beqz    t1, to_keepalive
    /* Receive by the edges, as a USB receiver's DPLL does: time each edge (SysTick) and take the bits from the time
     * since the last one, rounded to cells - a 0 at the edge, a 1 for each further cell (NRZI), the 0 after six 1s
     * dropped (stuffing). Every edge sets the time again, so the host's clock, the SYNC and the polls' lateness do
     * not add up over a packet. Between J and K the rising line goes first (SE1 for a moment), so an edge is timed by
     * the line that falls: the one high now (a4 its mask: D- in J, D+ in K). Once it has fallen the lines have
     * settled in the other state; if the other line is not high either, that is SE0 - the end. */
    li      a5, STK
    li      ra, 40
sw0:                                /* the lines settled in J or K */
    lw      t0, 0(a0)
    and     t0, t0, s1
    beq     t0, s0, 1f              /* J: D- high */
    xor     t1, s1, s0
    beq     t0, t1, 1f              /* K: D+ high */
    addi    ra, ra, -1
    bnez    ra, sw0
    j       exit
1:  mv      a4, t0
sy: lw      t0, 0(a0)               /* the SYNC's next edge: the time starts from it */
    and     t0, t0, a4
    beqz    t0, sy1
    addi    ra, ra, -1
    bnez    ra, sy
    j       exit                    /* no change: not a packet */
sy1:
    lw      t2, 0(a5)
    xor     a4, a4, s1
    la      a1, ch32rv_su_st + ST_RAW   /* the packet's words, made ready while the SYNC goes by */
    li      a2, 0
    li      s0, 1
    addi    a3, a1, RAWW * 4        /* past the last word: a packet longer is not ours */
    li      ra, 16
sy2:                                /* the SYNC's 0s, one cell apart, until its last bit, a 1 */
    lw      t0, 0(a0)
    and     t1, t0, a4
    beqz    t1, sy3
    lw      t0, 0(a0)
    and     t1, t0, a4
    beqz    t1, sy3
    addi    ra, ra, -1
    bnez    ra, sy2
    j       exit
sy3:
    lw      t1, 0(a5)
    and     t0, t0, s1
    beqz    t0, exit                /* SE0 in a SYNC */
    sub     t0, t1, t2
    addi    t0, t0, -16
    srai    t0, t0, 5               /* 1s since the last change */
    mv      t2, t1
    xor     a4, a4, s1
    li      ra, 16
    beqz    t0, sy2
    /* the SYNC's 1 and the PID's first 1s: the packet starts after the SYNC's 1, the run (for the stuffing) with it.
     * The word fills from bit 0; s0 is the next bit's place (one bit set): a 0 moves it, k 1s add (s0 << k) - s0.
     * tp is the last run of 1s less 6 (0: the next edge's 0 is the stuffed one). */
    addi    tp, t0, -6
    addi    t0, t0, -1              /* the PID's first 1s */
    bnez    t0, eon
    j       ep
ed: lw      t1, 0(a5)
ed1:
    and     t0, t0, s1
    beqz    t0, ese0                /* the other line is not high (it rises first between J and K): SE0 */
    xor     a4, a4, s1              /* the other line is the high one now */
eem:
    sub     t0, t1, t2
    addi    t0, t0, -16
    srai    t0, t0, 5               /* k: the 1s after this interval's 0 */
    mv      t2, t1
    beqz    tp, 1f                  /* after six 1s: this interval's 0 was stuffed */
    slli    s0, s0, 1               /* the 0 */
    beqz    s0, ewz
1:  addi    tp, t0, -6
    bnez    t0, eon
ep: lw      t0, 0(a0)               /* the high line falls: the edge. Already at the first poll: it came while */
    and     t1, t0, a4              /* the last was handled, a cell after it (elate) */
    beqz    t1, elate
ep2:
    .rept 8
    lw      t0, 0(a0)
    and     t1, t0, a4
    beqz    t1, ed
    .endr
    lw      t0, 0(a5)
    sub     t0, t0, t2
    addi    t0, t0, -260
    bltz    t0, ep2
    j       exit                    /* no change for 8 cells: not USB */
eon:                                /* k 1s */
    sltiu   t1, t0, 7
    beqz    t1, exit                /* seven 1s: a stuffing error */
    sll     t1, s0, t0
    sub     ra, t1, s0
    or      a2, a2, ra
    beqz    t1, eofl
    mv      s0, t1
    j       ep
eofl:                               /* the word is full: the 1s past it start the next */
    sw      a2, 0(a1)
    neg     t1, t0                  /* 32 - k, as a shift */
    srl     s0, s0, t1
    addi    a2, s0, -1
    addi    a1, a1, 4
    bgeu    a1, a3, exit            /* too long: not ours */
    j       ep
ewz:                                /* the word is full at its 0: the next starts empty */
    sw      a2, 0(a1)
    li      a2, 0
    li      s0, 1
    addi    a1, a1, 4
    bgeu    a1, a3, exit
    addi    tp, t0, -6
    bnez    t0, eon
    j       ep
elate:                              /* timed a cell after the last, not as seen late: the interval after it would
                                     * be short by as much, and in a run of 0s the lateness would add up */
    addi    t1, t2, 32
    j       ed1
ese0:                               /* SE0: its interval's bits, then (a4 0: at once here again) the end */
    beqz    a4, eope
    li      a4, 0
    j       eem
eope:                               /* SE0: t2 its time; the last word's bits are a2's below s0 */
    sw      a2, 0(a1)
    li      t0, 0                   /* the bits in the last word: s0's place */
    li      t1, 0x10000
    bltu    s0, t1, 1f
    addi    t0, t0, 16
    srli    s0, s0, 16
1:  li      t1, 0x100
    bltu    s0, t1, 1f
    addi    t0, t0, 8
    srli    s0, s0, 8
1:  li      t1, 0x10
    bltu    s0, t1, 1f
    addi    t0, t0, 4
    srli    s0, s0, 4
1:  li      t1, 4
    bltu    s0, t1, 1f
    addi    t0, t0, 2
    srli    s0, s0, 2
1:  li      t1, 2
    bltu    s0, t1, 1f
    addi    t0, t0, 1
1:  la      a5, ch32rv_su_st
    addi    t2, t2, 16              /* half a cell in, as the replies' timing has it */
    sw      t2, ST_TEOP(a5)
    lw      s0, ST_MDM(a5)          /* D-'s mask again: su_inwait reads it */
    addi    t1, a5, ST_RAW
    sub     t1, a1, t1
    slli    t1, t1, 3
    add     t0, t0, t1
eopw:
    sh      t0, ST_RBITS(a5)
    /* edges from now on are the next packet's: let them call again */
    li      t0, INTFR
    lw      t1, ST_EXTI(a5)
    sw      t1, 0(t0)
    call    ch32rv_su_decide        /* in flash: what to answer is settled well inside the turnaround */
    tail    ch32rv_su_exit

exit:
    li      t0, INTFR
    la      t1, ch32rv_su_st
    lw      t1, ST_EXTI(t1)
    sw      t1, 0(t0)
    tail    ch32rv_su_exit

/* The way out, in flash (RAM is the V003's scarcest): the other lines' edges to the core, the vector's own
 * pending dropped, the registers back. */
    .section .text.ch32rv_su_exit,"ax",@progbits
ch32rv_su_exit:
    /* the vector's other lines (attachInterrupt() on another pin 0..7): to the core's dispatch */
    li      t0, INTFR
    lw      t1, 0(t0)
    la      t2, ch32rv_su_st
    lw      t2, ST_EXTI(t2)
    not     t2, t2
    and     t1, t1, t2
    andi    a0, t1, 0xff
    beqz    a0, 1f
    call    ch32rv_exti_dispatch
    /* The edges this handler saw go by - the packet's own after its SYNC, the EOP's, those of our reply - left the
     * vector pending, and it was taken again for nothing (about 460 cycles a packet, 2026-12-02): drop that. An
     * edge since (a new packet, another line) makes it pending again. */
1:  li      t0, IPRR
    lui     t1, %hi(1 << 20)        /* EXTI7_0: 20 on CH32V003 and CH32V00x */
    sw      t1, 0(t0)
    li      t0, INTFR
    lw      t2, 0(t0)
    andi    t2, t2, 0xff
    beqz    t2, 2f
    li      t0, IPSR
    sw      t1, 0(t0)
2:  lw      s0, 0(sp)
    lw      s1, 4(sp)
    lw      tp, 8(sp)
    addi    sp, sp, 12
    mret

/* ch32rv_su_decide: the packet's PID is the low byte of the first word. Everything the next packet depends on is
 * settled here, in the order the packets came: the data toggle, the SETUP's number, the ring of OUT DATA, the IN slot.
 * The task (SW_Handler) only checks CRCs, answers the requests and fills slots. */
    .section .text.ch32rv_su_decide,"ax",@progbits
    .global ch32rv_su_decide
    .align 2
ch32rv_su_decide:
    addi    sp, sp, -4
    sw      ra, 0(sp)
    la      a5, ch32rv_su_st
    lbu     t0, ST_RAW(a5)          /* PID */
    srli    t1, t0, 4
    xori    t1, t1, 0x0f
    andi    t2, t0, 0x0f
    bne     t1, t2, bad            /* the check nibble */
    li      t1, 0xc3
    beq     t0, t1, isdata
    li      t1, 0x4b
    beq     t0, t1, isdata
    li      t1, 0xd2
    beq     t0, t1, isack
    li      t1, 0x69
    beq     t0, t1, istok
    li      t1, 0x2d
    beq     t0, t1, istok
    li      t1, 0xe1
    beq     t0, t1, istok
    j       ret0
bad:

    lbu     t1, ST_NBAD(a5)
    addi    t1, t1, 1
    sb      t1, ST_NBAD(a5)
    j       ret0
istok:                              /* address in bits 8..14, endpoint in 15..18 */
    lw      t1, ST_RAW(a5)
    srli    t2, t1, 8
    andi    t2, t2, 0x7f
    lbu     a3, ST_ADDR(a5)
    beq     t2, a3, 1f
    /* the address SET_ADDRESS gave, before its status's ACK came: the host had the status (the ACK was lost) and
     * moved on - take the address now, or the device stays at the old one and answers nothing */
    lbu     a4, ST_NADDR(a5)
    beqz    a4, 0f
    bne     t2, a4, 0f
    sb      a4, ST_ADDR(a5)
    sb      zero, ST_NADDR(a5)
    j       1f
0:  sb      zero, ST_EXPECT(a5)     /* another device's: no answer, and its DATA is not ours */
    j       ret0
1:  srli    t1, t1, 15
    andi    t1, t1, 0x0f
    li      t2, 0x69
    beq     t0, t2, isin
    sb      t0, ST_EXPECT(a5)
    sb      t1, ST_EXPECT_EP(a5)
    li      t2, 0x2d
    bne     t0, t2, 2f

    j       ret0
2:    nop
    j       ret0
isin:
    sb      zero, ST_EXPECT(a5)
    bnez    t1, inep
    lbu     a3, ST_STALL0(a5)
    beqz    a3, 2f
    la      a0, ch32rv_su_c_stall
    j       txc
2:  lbu     t2, ST_IN_CUR(a5)
    lbu     a3, ST_IN_RDY(a5)
    srl     a3, a3, t2
    andi    a3, a3, 1
    beqz    a3, innak
    li      a3, 1
    sb      a3, ST_SENT_EP(a5)
    slli    a0, t2, 4
    slli    t2, t2, 2
    add     a0, a0, t2              /* the slot * 20 */
    la      t2, ch32rv_su_c_in
    add     a0, a0, t2
intx:
    call    ch32rv_su_tx
    /* the host's ACK comes 2 to 7.5 cells after: wait for it here, as an
     * interrupt taken again could come too late for its SYNC */
    lw      ra, 0(sp)
    addi    sp, sp, 4
    lui     t2, %hi(su_inwait)
    jalr    x0, %lo(su_inwait)(t2)
inep:                               /* EP1 / EP2: the packet the task put, if any */
    li      t2, 3
    bgeu    t1, t2, nak
    slli    t2, t1, 2
    add     t2, t2, a5
    lw      a0, ST_EPIN-4(t2)
    beqz    a0, nak
    addi    t1, t1, 1
    sb      t1, ST_SENT_EP(a5)
    j       intx
innak:
nak:
    la      a0, ch32rv_su_c_nak
txc:
    call    ch32rv_su_tx
    j       ret0
isack:                              /* the host has the chunk: the other slot is next */
    lbu     t1, ST_SENT_EP(a5)
    beqz    t1, ret0
    sb      zero, ST_SENT_EP(a5)
    addi    t1, t1, -1
    beqz    t1, 3f
    slli    t1, t1, 2                /* EP1 / EP2: its packet is done */
    add     t1, t1, a5
    sw      zero, ST_EPIN-4(t1)
    j       kick
3:

    lbu     t1, ST_IN_CUR(a5)
    li      t2, 1
    sll     t2, t2, t1
    lbu     a4, ST_IN_RDY(a5)
    not     t2, t2
    and     a4, a4, t2
    sb      a4, ST_IN_RDY(a5)
    addi    t1, t1, 1
    li      t2, IN_N
    bltu    t1, t2, 4f
    li      t1, 0
4:  sb      t1, ST_IN_CUR(a5)
    lbu     t1, ST_IN_DONE(a5)
    addi    t1, t1, 1
    sb      t1, ST_IN_DONE(a5)
    j       kick
isdata:

    lbu     t1, ST_EXPECT(a5)
    beqz    t1, ret0
    sb      zero, ST_EXPECT(a5)
    li      t2, 0x2d
    beq     t1, t2, dsetup
    li      t2, 0xe1
    bne     t1, t2, ret0
    lbu     t2, ST_TOG(a5)
    bne     t0, t2, ackonly         /* the toggle we have had: sent again, as our ACK was lost */
    lbu     t1, ST_OH(a5)           /* OH / OT count on (mod 256): the slot is the count's low bits */
    lbu     a3, ST_OT(a5)
    sub     t2, t1, a3
    andi    t2, t2, 0xff
    li      a3, RING_N
    bltu    t2, a3, 2f
    j       nak                     /* the ring is full: the host sends it again */
2:  la      a0, ch32rv_su_c_ack     /* the handshake first: it has a deadline */
    call    ch32rv_su_tx
    la      a5, ch32rv_su_st
    lbu     t1, ST_OH(a5)
    andi    t2, t1, RING_N - 1      /* the slot */
    slli    a3, t2, 4
    slli    t2, t2, 2
    add     a3, a3, t2              /* the slot * 20 */
    add     a1, a5, a3
    lw      t0, ST_RAW(a5)
    sw      t0, ST_RING(a1)
    lw      t0, ST_RAW+4(a5)
    sw      t0, ST_RING+4(a1)
    lw      t0, ST_RAW+8(a5)
    sw      t0, ST_RING+8(a1)
    lw      t0, ST_RAW+12(a5)
    sw      t0, ST_RING+12(a1)
    lhu     t0, ST_RBITS(a5)
    sh      t0, ST_RING+16(a1)
    lbu     t0, ST_SEQ(a5)
    sb      t0, ST_RING+18(a1)
    addi    t1, t1, 1
    sb      t1, ST_OH(a5)
    lbu     t0, ST_TOG(a5)
    xori    t0, t0, 0x88            /* DATA0 <-> DATA1 */
    sb      t0, ST_TOG(a5)
    j       kick
ackonly:
    la      a0, ch32rv_su_c_ack
    j       txc
dsetup:                             /* a SETUP's DATA0: a new request, whatever came before */
    li      t2, 0xc3
    bne     t0, t2, ret0
    la      a0, ch32rv_su_c_ack
    call    ch32rv_su_tx
    la      a5, ch32rv_su_st
    lw      t0, ST_RAW(a5)
    sw      t0, ST_DRAW(a5)
    lw      t0, ST_RAW+4(a5)
    sw      t0, ST_DRAW+4(a5)
    lw      t0, ST_RAW+8(a5)
    sw      t0, ST_DRAW+8(a5)
    lw      t0, ST_RAW+12(a5)
    sw      t0, ST_DRAW+12(a5)
    lhu     t0, ST_RBITS(a5)
    sh      t0, ST_DBITS(a5)
    lbu     t0, ST_SEQ(a5)
    addi    t0, t0, 1
    sb      t0, ST_SEQ(a5)
    sb      t0, ST_DSEQ(a5)
    li      t0, 1
    sb      t0, ST_DPEND(a5)
    li      t0, 0x4b                /* the data stage begins with DATA1 */
    sb      t0, ST_TOG(a5)
    sb      zero, ST_IN_RDY(a5)     /* the last request's reply is not this one's */
    sb      zero, ST_IN_CUR(a5)
    sb      zero, ST_STALL0(a5)
    sb      zero, ST_SENT_EP(a5)
kick:
    li      a0, IPSR
    li      a1, 1 << 14
    sw      a1, 0(a0)
ret0:
    lw      ra, 0(sp)
    addi    sp, sp, 4
    ret

/* su_inwait: after an IN's DATA, the host's ACK comes 2 to 7.5 cells later: wait for it here rather than leave the
 * interrupt, which could be taken again too late for its SYNC. In RAM by default; CH32RV_SOFTUSB_INWAIT_FLASH=1 puts
 * it in flash (48 B less RAM; the ACK is seen later and about 8 % of the echo's speed goes, 2026-12-02). */
#if CH32RV_SOFTUSB_INWAIT_FLASH
    .section .text.ch32rv_su_inwait,"ax",@progbits
#else
    SU_SECTION
#endif
    .align 2
su_inwait:
    la      a0, ch32rv_su_st
    lw      a0, ST_PORT(a0)
    addi    a0, a0, 8               /* INDR */
    li      a3, STK
    lw      a2, 0(a3)
    addi    a2, a2, 512             /* 16 cells */
1:  lw      t0, 0(a0)
    and     t1, t0, s1
    beq     t1, s0, 2f
    jump    rx_go, t1               /* anything but J: a packet (its SYNC is timed by its own edges) */
2:
    lw      t1, 0(a3)
    sub     t1, t1, a2
    bltz    t1, 1b
    jump    exit, t1

    SU_SECTION

/* ch32rv_su_tx(words): send a packet from its bytes - SYNC, PID, data, CRC - doing the NRZI and the bit stuffing as
 * the cells go out (a 0 flips the line, a 1 keeps it, one more 0 after six 1s), then SE0 for two cells and J for one,
 * and let go. A word holds 3 bytes, LSB first, with a 1 above its last bit (bit 24, lower in a packet's last word); a
 * 0 word ends. Nothing is prepared per packet but its bytes. Every cell is timed by SysTick, 32 cycles apart (WAITC).
 * Waits for the host's EOP to end (J) and the turnaround first. */
/* ch32rv_su_tx: its start (the turnaround's wait, the pins to outputs) and its end (the pins let go) are not timed
 * to the cycle, so they run from flash; the cells and the EOP, which are, from RAM. */
    .section .text.ch32rv_su_tx,"ax",@progbits
    .global ch32rv_su_tx
    .align 2
ch32rv_su_tx:
    addi    sp, sp, -12
    sw      s0, 0(sp)
    sw      s1, 4(sp)
    sw      ra, 8(sp)
    /* start 2.5 cells after the host's EOP ended (its SE0 seen at TEOP, about
     * half a cell in: the EOP's J begins 1.5 cells later): within the 2 to 6.5
     * the reply must keep. */
    la      t1, ch32rv_su_st
    lw      t2, ST_TEOP(t1)
    addi    t2, t2, TA
    li      t0, STK
1:  lw      t1, 0(t0)
    sub     t1, t1, t2
    bltz    t1, 1b
    la      t2, ch32rv_su_st
    lw      a5, ST_PORT(t2)       /* CFGLR */
    addi    a2, a5, 0x10          /* BSHR */
    lw      a3, ST_BJ(t2)
    lw      a4, ST_MBOTH(t2)
    slli    s0, a4, 16
    or      a4, a4, s0            /* J ^ K: both pins' set and reset bits */
    sw      a3, 0(a2)
    lw      s1, ST_CFGIN(t2)      /* 4 in each pin's CFGLR field (floating input) */
    srli    s1, s1, 2             /* 1 in each field */
    slli    s0, s1, 4
    sub     s0, s0, s1            /* 0xf in each field */
    not     s0, s0
    lw      t1, 0(a5)
    and     t1, t1, s0            /* the fields cleared */
#ifdef CH32RV_SERIES_CH32V003
    slli    s0, s1, 1             /* push-pull, 2 MHz (MODE 10) */
#else
    mv      s0, s1                /* push-pull (V00x: MODE is one bit) */
#endif
    or      s0, t1, s0
    sw      s0, 0(a5)             /* the pins drive */
    lw      s0, ST_CFGIN(t2)
    or      t1, t1, s0            /* inputs, floating: for the end */
    sw      t1, ST_TEOP(t2)       /* kept here till the end */
    lw      a5, 0(a0)
    addi    a0, a0, 4
    mv      a1, a3                /* J, for the EOP */
    srli    a5, a5, 1             /* the SYNC's first bit, a 0: the first cell is K */
    xor     t1, a3, a4
    li      tp, -6                /* the run of 1s, less 6 */
    li      a3, 1                 /* a word's end */
    jump    tx_go, ra             /* to RAM (ra is saved; the cells use it as a scratch) */

    SU_SECTION
    /* The cells' clock is read here, in RAM: read in flash, the jump made the first cell later than its sled covers
     * (V006: 170 ns peak to peak against 21). */
tx_go:
    lw      t2, 0(t0)
    addi    t2, t2, 8             /* the first cell 16 cycles on; t2 is each write's time less 8 */
    la      s1, wc_sled
    j       cell
    /* A cell is 32 cycles: the work between two writes is kept to 7 instructions, a 0 and a 1 alike (9 after a sixth
     * 1). A word's end falls through to the next word's load, and that word's first bit falls through again: on V006
     * the taken branches there made the cell late by its whole slack, and its edge came 8 cycles (a quarter of a
     * cell) late - a host's receiver refused about a third of DATA packets; the bit in a word pays one taken branch
     * instead. */
flip:
    xor     t1, t1, a4            /* a 0: the line flips */
    li      tp, -6
cell:
    WAITC   wc, 1
    sw      t1, 0(a2)
    addi    t2, t2, 32
    bne     a5, a3, nbit
nextw:
    lw      a5, 0(a0)
    addi    a0, a0, 4
    beqz    a5, txeop
nbit:
    andi    ra, a5, 1
    srli    a5, a5, 1
    beqz    ra, flip
    addi    tp, tp, 1             /* a 1: the line stays */
    bnez    tp, cell
    slli    a5, a5, 1             /* the sixth 1: a 0 into the bits, sent next (the word's 1 above them moves up) */
    j       cell
txeop:
    srli    t1, a4, 16
    slli    t1, t1, 16            /* SE0: both pins reset (J ^ K's upper half) */
    /* the EOP on the cells' cycle too: written after a plain wait, the last cell came out 1..5 cycles short and
     * hosts behind a hub refused most packets (2026-12-02) */
    la      s1, we1_sled
    WAITC   we1, 1
    sw      t1, 0(a2)             /* SE0, two cells */
    addi    t2, t2, 64
    la      s1, we2_sled
    WAITC   we2, 1
    sw      a1, 0(a2)             /* J, one cell */
    addi    t2, t2, 40            /* + the 8 t2 runs early by */
    jump    su_tx_done, t1        /* to flash: the J's end only needs to come after its cell */

    .section .text.ch32rv_su_tx,"ax",@progbits
su_tx_done:
4:  lw      t1, 0(t0)
    sub     t1, t1, t2
    bltz    t1, 4b
    la      t1, ch32rv_su_st
    lw      a5, ST_TEOP(t1)
    lw      t2, ST_EXTI(t1)
    lw      t1, ST_PORT(t1)
    sw      a5, 0(t1)             /* the pins let go */
    li      t0, INTFR             /* our own edges are not a packet */
    sw      t2, 0(t0)
    lw      s0, 0(sp)
    lw      s1, 4(sp)
    lw      ra, 8(sp)
    addi    sp, sp, 12
    ret

    SU_SECTION
/* The keep-alive and the bus reset: not timed to the bit, so run from flash (the RAM is the V003's scarce 2 KB).
 * RAM and flash are too far apart for a branch: absolute jumps both ways. */
to_keepalive:
    lui     t2, %hi(keepalive)
    jalr    x0, %lo(keepalive)(t2)

    .section .text.ch32rv_su_keepalive,"ax",@progbits
    .align 2
keepalive:
    /* SE0: a keep-alive (2 cells) or a bus reset (10 ms). Step the HSI trim by
     * the time since the last keep-alive (48000 cycles when HSI is right). */
    li      a3, STK
    lw      t0, 0(a3)
    la      a5, ch32rv_su_st
    lw      t1, ST_LASTKA(a5)
    sw      t0, ST_LASTKA(a5)
    sub     t1, t0, t1
    li      t2, 48000
    sub     t1, t1, t2              /* error in cycles over 1 ms */
    li      t2, 4000
    bge     t1, t2, 6f              /* not a 1 ms gap */
    li      t2, -4000
    blt     t1, t2, 6f
    li      t2, 40                  /* above +40 (0.08 %): HSI fast, trim down */
    bge     t1, t2, 4f
    li      t2, -40
    blt     t1, t2, 5f
    j       6f
4:  lbu     t2, ST_TRIM(a5)
    beqz    t2, 6f
    addi    t2, t2, -1
    j       7f
5:  lbu     t2, ST_TRIM(a5)
    li      t0, 31
    bgeu    t2, t0, 6f
    addi    t2, t2, 1
7:  sb      t2, ST_TRIM(a5)
    li      t0, RCC_CTLR
    lw      t1, 0(t0)
    andi    t1, t1, -249            /* ~0xf8: HSITRIM (bits 7:3) */
    slli    t2, t2, 3
    or      t1, t1, t2
    sw      t1, 0(t0)
6:  lbu     t1, ST_NKA(a5)
    addi    t1, t1, 1
    sb      t1, ST_NKA(a5)
    /* wait for the SE0 to end: a long one is a bus reset */
    li      a5, 400                 /* polls: ~3600 cycles = 75 us */
8:  lw      t0, 0(a0)
    and     t0, t0, s1
    bnez    t0, to_exit
    addi    a5, a5, -1
    bnez    a5, 8b
    call    ch32rv_su_bus_reset
    la      a0, ch32rv_su_st        /* the call took a0 */
    lw      a0, ST_PORT(a0)
    addi    a0, a0, 8
9:  lw      t0, 0(a0)               /* the rest of the reset */
    and     t0, t0, s1
    beqz    t0, 9b
to_exit:
    lui     t2, %hi(exit)
    jalr    x0, %lo(exit)(t2)
#endif
