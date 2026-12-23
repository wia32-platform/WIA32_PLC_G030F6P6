#include "wia_vm.h"

/* The only jump whose target address is unknown prior to runtime (taken from a register),
 * so the PC check remains here - and only here. */

void JMP(void){
    const uint32_t target = cpu.R[OP_A5].ui;

    if (!vm_pc_ok(target))
    {
        cpu.State = MODEERROR_;
        return;
    }
    PC = target;
}

/*
 * RegisterWideImmediate
 * | opcode | register | sign | immediate value |
 * |31    24|23      20|  19  |18              0|
 *
 * */

void JMPI(void){
    if(dec.ui&1<<23)
    {
        PC-=(IMMVAL23BIT<<2);
    }
    else
    {
        PC+=(IMMVAL23BIT<<2);
    }
}

/*
 * RegisterWideImmediate
 * | opcode | register | sign | immediate value |
 * |31    24|23      20|  19  |18              0|
 *
 * */
void JTRUE(void)
{
    if (cpu.R[OP_A].ui > 0)
    {
        if(dec.ui&1<<19)
        {
            PC-=(IMMVAL18BIT<<2);
        }
        else
        {
            PC+=(IMMVAL18BIT<<2);
        }
    }
    else
    {
        PC+=4;
    }
}

void JFLSE(void)
{
    if (cpu.R[OP_A].ui == 0)
    {
        if(dec.ui&1<<19)
        {
            PC-=(IMMVAL18BIT<<2);
        }
        else
        {
            PC+=(IMMVAL18BIT<<2);
        }
    }
    else
    {
        PC+=4;
    }
}

/* RegisterBitLabel group
 * | opcode | register | bit  |  sign | immediate value |
 * |31    24|23      20|19  15|   14  | 13             0|
 *
 * */

void JISBIT(void)
{
    if (cpu.R[OP_A].ui & (1U << BITNUM))
    {
                 if(dec.ui&1<<14)
                {
                      PC-=(IMMVAL14BIT<<2);
                }
                 else
                 {
                     PC+=(IMMVAL14BIT<<2);
                 }
    }
    else
    {
        PC += 4;
    }
}

void JNOBIT(void)
{
    if (!(cpu.R[OP_A].ui & (1U << BITNUM)))
    {
                 if(dec.ui&1<<14)
                {
                      PC-=(IMMVAL14BIT<<2);
                }
                 else
                 {
                     PC+=(IMMVAL14BIT<<2);
                 }
    }
    else
    {
        PC += 4;
    }
}

/*
 * RR4bitImmediate
 * | opcode | register | register  |  sign | immediate value |
 * |31    24|23      20|19       16|   15  | 14             0|
 *
 * */

void JISMSK(void)
{
    if (cpu.R[OP_A].ui & cpu.R[OP_B].ui)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}

void JNEQL(void)
{
    if (cpu.R[OP_A].i != cpu.R[OP_B].i)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}

void JGRE(void)
{
    if (cpu.R[OP_A].i > cpu.R[OP_B].i)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}

#if VM_FLOAT_SUPPORT
void JGREF(void)
{
    if (cpu.R[OP_A].f > cpu.R[OP_B].f)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}
#endif /* VM_FLOAT_SUPPORT */

void JGEQ(void)
{
    if (cpu.R[OP_A].i >= cpu.R[OP_B].i)       /* signed, like JGRE / JLEQ */
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}

#if VM_FLOAT_SUPPORT
void JGEQF(void)
{
    if (cpu.R[OP_A].f >= cpu.R[OP_B].f)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}
#endif /* VM_FLOAT_SUPPORT */

void JLEQ(void)
{
    if (cpu.R[OP_A].i <= cpu.R[OP_B].i)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}

#if VM_FLOAT_SUPPORT
void JLEQF(void)
{
    if (cpu.R[OP_A].f <= cpu.R[OP_B].f)
    {
        if(dec.ui&1<<15)
        {
              PC-=(IMMVAL15BIT<<2);
        }
         else
         {
             PC+=(IMMVAL15BIT<<2);
         }
    }
    else
    {
        PC += 4;
    }
}
#endif /* VM_FLOAT_SUPPORT */
