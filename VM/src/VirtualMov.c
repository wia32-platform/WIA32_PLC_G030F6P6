#include "wia_vm.h"

/*
 *   Registers3 group
 *   AND OR XOR SHL SHR SAR
 *  | opcode | register | register | register | value |
 *  |31    24|23      19|18      14| 13      9|8     0|
 * */

void MOV(void)     {cpu.R[OP_A5].ui = cpu.R[OP_B5].ui;                                 PC+=4;}

void MOVARR(void)
{
        /* length and addresses come from registers - check the ranges once, not for every byte */
        const uint32_t dst = cpu.R[OP_A5].ui;
        const uint32_t src = cpu.R[OP_B5].ui;
        const uint32_t cnt = cpu.R[OP_C5].ui;

        if (cnt != 0u && (!mem_wr_ok(dst, cnt) || !mem_rd_ok(src, cnt)))
        {
            cpu.State = MODEERROR_;
            return;
        }
        for (uint32_t i = 0; i < cnt; i++)
        {
            memory[dst + i] = mem_rd8(src + i);   /* mem_rd8: the source may reside in Flash */
        }
        PC+=4;
}

/*Register1ValueDirective
 *
 * RegisterWideImmediate
 * | opcode | register | immediate value |
 * |31    24|23      20|19              0|
 *
 * */

void MOVI(void)    {cpu.R[OP_A5].i = IMMVAL_SM19;                       PC+=4;}   /* signed: MOVI R1 -5 */

#if VM_FLOAT_SUPPORT
/* MOVFR: Rb = (int)Rb.f (float to integer, in place) */
void MOVFR(void)
{
    cpu.R[OP_B5].i = (int)cpu.R[OP_B5].f;
    PC += 4;
}
#endif /* VM_FLOAT_SUPPORT */
