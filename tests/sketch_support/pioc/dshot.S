#include <ch32rv_pioc.inc>
/* A copy of libraries/CH32RVPioc/examples/PiocDshot/dshot.S (tests/unit checks they match). */

/* DShot on IO0: a 16-bit frame to a motor's ESC and, in bidirectional DShot, the ESC's answer on the same line. The
 * commands:
 *   1  a frame, the line low between frames (plain DShot)
 *   2  a frame upside down, the line high between frames (bidirectional DShot), then the answer, IO0 an
 *      input from the frame's end to the next frame
 *   3  the answer alone
 * The frame is d8 (the high byte, sent first) and d9. Counted in the PIOC's cycles:
 *   a 0's pulse lasts 3 * d1 + 4, a 1's twice that, a bit 6 * d1 + 3 * d2 + 16
 * The answer comes about 30 us after the frame, at 5/4 of its bit rate: the line falls, then 20 bits, each a change
 * of level for a 1 and none for a 0. From each change the program waits half a bit, 3 * d3 + about 13 cycles, and
 * looks for the next one for a bit, 5 * d4 + 8: a change is a 1 and starts the time again (so the ESC's clock may be
 * off by several per cent), none is a 0. The 20 bits go to d10 (the first four, low), d11 and d12.
 * d5: how long the answer may take to begin, in 1280 cycles (0: without a limit).
 * cmd.out 0 when it is done, 1 without an answer; each with the request set. */
.equ T_PULSE, SFR_DATA_REG1
.equ T_REST,  SFR_DATA_REG2
.equ T_HALF,  SFR_DATA_REG3
.equ T_BIT,   SFR_DATA_REG4
.equ LIMIT,   SFR_DATA_REG5
.equ FRAME_H, SFR_DATA_REG8
.equ FRAME_L, SFR_DATA_REG9
.equ G2,      SFR_DATA_REG10            // the answer's 20 bits
.equ G1,      SFR_DATA_REG11
.equ G0,      SFR_DATA_REG12
.equ CMD,     SFR_DATA_REG13
.equ NBIT,    SFR_DATA_REG14
.equ TURN,    SFR_DATA_REG15

.macro  TURNS n                         // 3 * n + 1 cycles
        MOV    \n, A
        MOVA   TURN
TU\@:   DECSZ  TURN
        JMP    TU\@
.endm
.macro  TAKE bit                        // the answer's next bit
        \bit   SFR_STATUS_REG, SB_FLAG_C
        RCL    G0
        RCL    G1
        RCL    G2
        DECSZ  NBIT
.endm

PIOC_BEGIN dshot
        DW     0x0000                   // word 0: reserved
START:  MOVA1F 0x00                     // IO0 an input until a frame
WAIT:   WAITB  WB_DATA_MW_SR_1
        MOV    SFR_CTRL_WR, A
        MOVA   CMD
        BTSS   CMD, 0
        JMP    UPSIDE
        BTSC   CMD, 1
        JMP    LISTEN
        BC     SFR_PORT_IO, SB_PORT_OUT0   // 1: low between frames
        JMP    SEND
UPSIDE: BS     SFR_PORT_IO, SB_PORT_OUT0   // 2: high between frames

SEND:   MOVA1F 0x01                     // IO0 an output
        MOVL   16
        MOVA   NBIT
TX:     RCL    FRAME_L                  // the bit to send into C
        RCL    FRAME_H
        MOVL   1
        XOR    SFR_PORT_IO, F           // OUT0 the other way: the pulse begins
        TURNS  T_PULSE
        MOVL   1
        BTSS   SFR_STATUS_REG, SB_FLAG_C
        XOR    SFR_PORT_IO, F           // a 0's ends here
        TURNS  T_PULSE
        MOVL   1
        BTSC   SFR_STATUS_REG, SB_FLAG_C
        XOR    SFR_PORT_IO, F           // a 1's ends here
        TURNS  T_REST
        DECSZ  NBIT
        JMP    TX
        BTSC   CMD, 0
        JMP    GOOD                     // 1: no answer comes

LISTEN: MOVA1F 0x00                     // an input: the ESC has the line
        CLR    TURN
FALL:   BTSS   SFR_PORT_IO, SB_PORT_IN0
        JMP    FELL
        DECSZ  TURN
        JMP    FALL
        MOVL   0
        IOR    LIMIT, A
        JZ     FALL                     // no limit
        DECSZ  LIMIT
        JMP    FALL
        MOVL   1                        // nobody answered
        JMP    DONE
FELL:   MOVL   20
        MOVA   NBIT

ISLOW:  TURNS  T_HALF
LOW1:   MOV    T_BIT, A
        MOVA   TURN
LOW2:   BTSC   SFR_PORT_IO, SB_PORT_IN0
        JMP    ROSE
        DECSZ  TURN
        JMP    LOW2
        TAKE   BC                       // no change: a 0
        JMP    LOW1
        JMP    GOOD
ROSE:   TAKE   BS                       // a change: a 1
        JMP    ISHIGH
        JMP    GOOD

ISHIGH: TURNS  T_HALF
HIGH1:  MOV    T_BIT, A
        MOVA   TURN
HIGH2:  BTSS   SFR_PORT_IO, SB_PORT_IN0
        JMP    SANK
        DECSZ  TURN
        JMP    HIGH2
        TAKE   BC
        JMP    HIGH1
        JMP    GOOD
SANK:   TAKE   BS
        JMP    ISLOW

GOOD:   CLRA
DONE:   MOVA   SFR_CTRL_RD
        BS     SFR_SYS_CFG, SB_INT_REQ
        JMP    WAIT
PIOC_END dshot
