#include "wia_vm.h"

/*
 *   Registers3 group
 *   ADD SUB MUL DIV
 *  | opcode | register | register | register | value |
 *  |31    24|23      19|18      14| 13      9|8     0|
 * */

void ADD(void)      {  cpu.R[OP_A5].i =(cpu.R[OP_B5].i+cpu.R[OP_C5].i);                                       PC+=4;}
void SUB(void)      {  cpu.R[OP_A5].i =(cpu.R[OP_B5].i-cpu.R[OP_C5].i);                                       PC+=4;}
void MUL(void)      {  cpu.R[OP_A5].i =(cpu.R[OP_B5].i*cpu.R[OP_C5].i);                                       PC+=4;}
/* Signed division, rounds toward zero. Divisor 0: RA is left unchanged (same as DIVI / DIVM). */
void DIV(void)
{
    const int32_t d = cpu.R[OP_C5].i;
    if (d == -1)      { cpu.R[OP_A5].ui = 0u - cpu.R[OP_B5].ui; }          /* avoids INT32_MIN / -1 overflow */
    else if (d != 0)  { cpu.R[OP_A5].i = cpu.R[OP_B5].i / d; }
    PC+=4;
}

/*
 * Register1ValueDirective group
 * ADDI SUBBI MULI DIVI
 * | opcode | register | immediate value |
 * |31    24|23      19|18              0|
 *
 * */
/* The immediate is signed (sign + magnitude, see IMMVAL_SM19): ADDI R1 -3, SUBI R1 -7, MULI R1 -2, DIVI R1 -4 */
void ADDI(void)    { cpu.R[OP_A5].ui+=(uint32_t)IMMVAL_SM19;                                               PC+=4;}
void SUBI(void)    { cpu.R[OP_A5].ui-=(uint32_t)IMMVAL_SM19;                                               PC+=4;}
void MULI(void)    { cpu.R[OP_A5].ui*=(uint32_t)IMMVAL_SM19;                                               PC+=4;}
void DIVI(void)
{
    int32_t imm = IMMVAL_SM19;
    if (imm == -1)      { cpu.R[OP_A5].ui = 0u - cpu.R[OP_A5].ui; }       /* negate: avoids INT32_MIN / -1 overflow */
    else if (imm != 0)  { cpu.R[OP_A5].i /= imm; }                        /* signed division, like DIV              */
    PC+=4;                                                                 /* imm == 0: no division (same as DIV)    */
}

/*
 * RegisterWideImmediate
 * | opcode | register | immediate value |
 * |31    24|23      20|19              0|
 *
 * */

void ADDM(void)    { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui+=  mem_rd8(IMMVAL20BIT);                                                PC+=4;}
void SUBM(void)    { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui-=  mem_rd8(IMMVAL20BIT);                                                PC+=4;}
void MULM(void)    { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui*=  mem_rd8(IMMVAL20BIT);                                                PC+=4;}
void DIVM(void)
{
    if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;}
    const int32_t d = mem_rd8(IMMVAL20BIT);                    /* byte operand: 0..255 */
    if (d != 0) { cpu.R[OP_A].i /= d; }                        /* signed dividend */
    PC+=4;
}

#if VM_FLOAT_SUPPORT
/* ADDFI / SUBFI: 17-bit signed value, scaled by SCALES_DIVIDERS[bits 18..17] */
void ADDFI(void)
{
    const int32_t  scaled = SIGN_EXTEND_17(dec.ui & 0x1FFFFu);
    const uint32_t index  = (dec.ui >> 17) & 0x3u;
    cpu.R[OP_A].f += (float)scaled / SCALES_DIVIDERS[index];
    PC += 4;
}

void SUBFI(void)
{
    const int32_t  scaled = SIGN_EXTEND_17(dec.ui & 0x1FFFFu);
    const uint32_t index  = (dec.ui >> 17) & 0x3u;
    cpu.R[OP_A].f -= (float)scaled / SCALES_DIVIDERS[index];
    PC += 4;
}
#endif /* VM_FLOAT_SUPPORT */
