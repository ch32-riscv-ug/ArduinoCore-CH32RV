#include <ch32rv_pioc.inc>
/* A copy of libraries/CH32RVPioc/examples/PiocDht/dht.S (tests/unit checks they match). */

/* A DHT11 / DHT22 (AM2302) reader on IO0: the pad is an output 0 to hold the line low and an input to let it go to
 * the pull-up; it is never driven high.
 *
 * Time is counted in microseconds: d1 turns of 3 cycles and about 4 more make one (the host works d1 out from the
 * PIOC's clock). Each command:
 *   the start pulse, low d0 milliseconds (0: none, the program only listens), then the line let go;
 *   the sensor's answer, about 80 us low and 80 us high;
 *   40 bits, first the highest of the first byte: about 50 us low, then high 26 us for a 0 or 70 us for a 1, so the
 *   line is looked at 45 us after it rises.
 * cmd.out 0 with the five bytes in d8 .. d12, 1 broken off (a level that lasted over 200 us); each with the request
 * set. Without an answer it waits on; the host times out and begins it again. */
.equ MS,      SFR_DATA_REG0
.equ US,      SFR_DATA_REG1
.equ T0,      SFR_DATA_REG2
.equ T1,      SFR_DATA_REG3
.equ NBIT,    SFR_DATA_REG4
.equ LEFT,    SFR_DATA_REG5             // microseconds left for a level
.equ FLAG,    SFR_DATA_REG6
.equ B0,      SFR_DATA_REG8             // the bytes: d8 .. d12
.equ B1,      SFR_DATA_REG9
.equ B2,      SFR_DATA_REG10
.equ B3,      SFR_DATA_REG11
.equ B4,      SFR_DATA_REG12
.equ TOUT,    0                         // FLAG: a level lasted too long

PIOC_BEGIN dht
        DW     0x0000                   // word 0: reserved
        JMP    START
        ORG    0x0008
// A microseconds (1 .. 255): A x (3 x US + 4) cycles and the call
DLY:    MOVA   T1
D1:     MOV    US, A
        MOVA   T0
D0:     DECSZ  T0
        JMP    D0
        DECSZ  T1
        JMP    D1
        RET
.macro  WAITUS n
        MOVL   \n
        CALL   DLY
.endm
// until IO0 is high (UNTIL_H) or low (UNTIL_L); FLAG.TOUT after 200 us
UNTIL_H: MOVL  200
        MOVA   LEFT
UH:     BTSC   SFR_PORT_IO, SB_PORT_IN0
        RET
        WAITUS 1
        DECSZ  LEFT
        JMP    UH
        BS     FLAG, TOUT
        RET
UNTIL_L: MOVL  200
        MOVA   LEFT
UL:     BTSS   SFR_PORT_IO, SB_PORT_IN0
        RET
        WAITUS 1
        DECSZ  LEFT
        JMP    UL
        BS     FLAG, TOUT
        RET

START:  MOVA1F 0x00                     // IO0 an input
WAIT:   WAITB  WB_DATA_MW_SR_1
        MOV    SFR_CTRL_WR, A           // the command (any)
        CLR    FLAG
        MOVL   0
        IOR    MS, A
        JZ     ANSWER
        BC     SFR_PORT_IO, SB_PORT_OUT0   // the start pulse; the 0 each time, as it does not last while an input
        BS     SFR_PORT_DIR, SB_PORT_DIR0
PULSE:  WAITUS 250
        WAITUS 250
        WAITUS 250
        WAITUS 250
        DECSZ  MS
        JMP    PULSE
        BC     SFR_PORT_DIR, SB_PORT_DIR0  // let go
        WAITUS 10                       // the pull-up takes the line high
ANSWER: BTSC   SFR_PORT_IO, SB_PORT_IN0    // the sensor takes it low 20 to 200 us later
        JMP    ANSWER
        CALL   UNTIL_H
        CALL   UNTIL_L
        MOVL   40
        MOVA   NBIT
BIT:    CALL   UNTIL_H
        WAITUS 45
        BC     SFR_STATUS_REG, SB_FLAG_C
        BTSC   SFR_PORT_IO, SB_PORT_IN0    // still high: a 1
        BS     SFR_STATUS_REG, SB_FLAG_C
        RCL    B4                       // in at d12's bottom: after 40, the first bit is d8's bit 7
        RCL    B3
        RCL    B2
        RCL    B1
        RCL    B0
        CALL   UNTIL_L
        BTSC   FLAG, TOUT               // seen here for every level before it
        JMP    BROKEN
        DECSZ  NBIT
        JMP    BIT
        CLRA
        JMP    DONE
BROKEN: MOVL   1
DONE:   MOVA   SFR_CTRL_RD
        BS     SFR_SYS_CFG, SB_INT_REQ
        JMP    WAIT
PIOC_END dht
