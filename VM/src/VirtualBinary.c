#include "wia_vm.h"

/* RegisterShiftValue group
 * ANDI ORI XORI SHLI SHRI SARI
 *
 * | opcode | register | BinnerShift | value |
 * |31    24|23      19|18         16|15    0|
 *
 * */
void ANDI(void)    { cpu.R[OP_A5].ui=(cpu.R[OP_A5].ui&IMMVAL16BIT);                                PC+=4;}
void ORI(void)     { cpu.R[OP_A5].ui=(cpu.R[OP_A5].ui|IMMVAL16BIT);                                PC+=4;}
void XORI(void)    { cpu.R[OP_A5].ui=(cpu.R[OP_A5].ui^IMMVAL16BIT);                                PC+=4;}
void SHLI(void)    {
    cpu.R[OP_A5].ui=cpu.R[OP_A5].ui<<IMMVAL16BIT;
    PC+=4;
}
void SHRI(void)    { cpu.R[OP_A5].ui=(cpu.R[OP_A5].ui>>IMMVAL16BIT);                                 PC+=4;}
/* Arithmetic shift right: the sign bit is replicated. Counts above 31 act as 31. */
void SARI(void)
{
    uint32_t n = IMMVAL16BIT;
    if (n > 31u) n = 31u;
    cpu.R[OP_A5].i >>= n;
    PC+=4;
}

/*
 *   Registers3 group
 *   AND OR XOR SHL SHR SAR
 *  | opcode | register | register | register | value |
 *  |31    24|23      19|18      14| 13      9|8     0|
 * */

void AND(void)     { cpu.R[OP_A5].i=(cpu.R[OP_B5].i&cpu.R[OP_C5].ui);                          PC+=4;}
void OR(void)      { cpu.R[OP_A5].ui=(cpu.R[OP_B5].ui|cpu.R[OP_C5].ui);                        PC+=4;}
void XOR(void)     { cpu.R[OP_A5].i=(cpu.R[OP_B5].ui^cpu.R[OP_C5].ui);                         PC+=4;}
void SHL(void)     { cpu.R[OP_A5].ui=(cpu.R[OP_B5].ui<<cpu.R[OP_C5].ui);                       PC+=4;}
void SHR(void)     { cpu.R[OP_A5].ui=(cpu.R[OP_B5].ui>>cpu.R[OP_C5].ui);                       PC+=4;}
void SAR(void)
{
    uint32_t n = cpu.R[OP_C5].ui;
    if (n > 31u) n = 31u;
    cpu.R[OP_A5].i = cpu.R[OP_B5].i >> n;
    PC+=4;
}
void NOT(void)     { buffer.ui =~cpu.R[OP_B5].ui; cpu.R[OP_A5].ui = buffer.ui;                 PC+=4;}

/*
 * RegisterWideImmediate
 * | opcode | register | immediate value |
 * |31    24|23      20|19              0|
 *
 * */
void ANDM(void)    { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui &= mem_rd8(IMMVAL20BIT);                                     PC+=4;}
void NANDM(void)   { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui &=(~(mem_rd8(IMMVAL20BIT)&1));                               PC+=4;}
void ORM(void)     { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].ui |= mem_rd8(IMMVAL20BIT);                                     PC+=4;}
void XORM(void)    { if(!VM_IMM_RD_OK(IMMVAL20BIT,1u)){cpu.State=MODEERROR_;return;} cpu.R[OP_A].i  ^= mem_rd8(IMMVAL20BIT);                                     PC+=4;}

/* RegisterBitLabel group
 * | opcode | register | bit  |  sign | immediate value |
 * |31    24|23      20|19  15|   14  | 13             0|
 *
 * */

void SBIT(void) {cpu.R[OP_A5].ui |= (1 << IMMVAL14BIT);    PC += 4;}

void CBIT(void) {cpu.R[OP_A5].ui &= ~(1 << IMMVAL14BIT);   PC += 4;}

void RBIT(void) { cpu.R[OP_A5].ui ^= (1 << IMMVAL14BIT);   PC += 4;}
