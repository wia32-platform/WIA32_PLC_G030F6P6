/*
 * staticshiftconst.h
 *
 *  Created on: Sep 12, 2026
 *      Author: acera
 */

#ifndef INC_STATICSHIFTCONST_H_
#define INC_STATICSHIFTCONST_H_

#include "wia_vm.h"

typedef enum {
    RA4bit = 20,
    RB4bit = 16,
    RC4bit = 12,

    RA5bit = 19,
    RB5bit = 14,
    RC5bit =  9,
    RD5bit =  4,

    BitNUM = 15,

    MASK_4BIT = 0b1111,
    MASK_5BIT = 0b11111
} REGSHIFT;

typedef enum {
    SLDIncrement =                         13,
    SLDDecrement =                         12,
    SLD5bitImm   =              0b11111111111,

} RR5bitImmediate;

/**
 * ADDI   SUBBI MULI   DIVI
 * ADDFI  SUBFI MULFI  DIVFI
 * ANDI   ORI   XORI
 * @opcode|register  |  value   |
 * 31   24|23      19|18       0|
 */

#define OP_A    (((dec.ui) >> RA4bit) & MASK_4BIT)
#define OP_B    (((dec.ui) >> RB4bit) & MASK_4BIT)
#define OP_C    (((dec.ui) >> RC4bit) & MASK_4BIT)

#define OP_A5   (((dec.ui) >> RA5bit) & MASK_5BIT)
#define OP_B5   (((dec.ui) >> RB5bit) & MASK_5BIT)
#define OP_C5   (((dec.ui) >> RC5bit) & MASK_5BIT)
#define OP_D5   (((dec.ui) >> RD5bit) & MASK_5BIT)

#define BITNUM   (((dec.ui) >> BitNUM) & MASK_5BIT)

#define IMMVAL24BIT   (dec.ui & 0b111111111111111111111111)
#define IMMVAL23BIT   (dec.ui & 0b11111111111111111111111)
#define IMMVAL22BIT   (dec.ui & 0b1111111111111111111111)
#define IMMVAL21BIT   (dec.ui & 0b111111111111111111111)
#define IMMVAL20BIT   (dec.ui & 0b11111111111111111111)
#define IMMVAL19BIT   (dec.ui & 0b1111111111111111111)

#define IMMVAL18BIT   (dec.ui & 0b111111111111111111)

/* Signed 19-bit immediate, sign + magnitude: bit 18 = sign, bits 17..0 = magnitude (range -262143..262143).
 * Used by MOVI, ADDI, SUBI, MULI, DIVI; the assembler (Register1ValueDirective) encodes it the same way. */
#define IMMVAL_SM19   ((dec.ui & 0x40000u) ? -(int32_t)(dec.ui & 0x3FFFFu) : (int32_t)(dec.ui & 0x3FFFFu))
#define IMMVAL17BIT   (dec.ui & 0b11111111111111111)
#define IMMVAL16BIT   (dec.ui & 0b1111111111111111)

#define IMMVAL15BIT   (dec.ui & 0b111111111111111)
#define IMMVAL14BIT   (dec.ui & 0b11111111111111)
#define IMMVAL13BIT   (dec.ui & 0b1111111111111)

#define IMMVAL12BIT   (dec.ui & 0b111111111111)
#define IMMVAL11BIT   (dec.ui & 0b11111111111)
#define IMMVAL10BIT   (dec.ui & 0b1111111111)
#define IMMVAL9BIT    (dec.ui & 0b111111111)

#define SLIncrement     ((dec.ui)&(1 << SLDIncrement))
#define SLDecrement     ((dec.ui)&(1 << SLDDecrement))

#endif
