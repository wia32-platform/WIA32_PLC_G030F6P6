#include "wia_vm.h"

/*
 * RWCNTX - Saves kernel values to shadow registers and moves the program counter to address 0.
 * The Status Register flags are used to determine which event reset the program counter at address 0
 * (for example, a system timer for task change, an error, and other events).
 *

RWCNTX group

 * | opcode |   rdwr   | immediate value |
 * |31    24|23      20|19              0|
 *
 * */
void RWCNTX(void)
{
    const int cntxcode = OP_A;
    cpu.mask = IMMVAL20BIT;

    /* mask field: value <= 64 (GET) / <= 60 (SET) is a REGISTER NUMBER; a greater value is an ADDRESS
     * in data memory holding a pointer to the context. Program data starts at address 0, so a context
     * pointer variable must reside at an address > 64 (otherwise it will be interpreted as a register). */

    if (cntxcode == GET_CONTEXT_FROM_MEMORY)
    {
        if (cpu.mask > CONTEXT_REGISTERS_SIZE)
        {
            if (!mem_rd_ok(cpu.mask, 4u)) { cpu.State = MODEERROR_; return; }
            buffer.b[0] = mem_rd8(cpu.mask + 3);
            buffer.b[1] = mem_rd8(cpu.mask + 2);
            buffer.b[2] = mem_rd8(cpu.mask + 1);
            buffer.b[3] = mem_rd8(cpu.mask);
        }
        else
        {
            if (cpu.mask >= 32u) { cpu.State = MODEERROR_; return; }   /* cpu.R[] - 32 registers */
            buffer.ui = cpu.R[cpu.mask].ui;
        }
        /* context address comes from memory/register - cannot be verified statically */

        if (!mem_rd_ok(buffer.ui, CONTEXT_REGISTERS * 4u)) { cpu.State = MODEERROR_; return; }

        for (int i = 0; i < CONTEXT_REGISTERS; i++)
        {
            cpu.R[i].b[3] = mem_rd8((i * 4) + buffer.ui);
            cpu.R[i].b[2] = mem_rd8((i * 4) + buffer.ui + 1);
            cpu.R[i].b[1] = mem_rd8((i * 4) + buffer.ui + 2);
            cpu.R[i].b[0] = mem_rd8((i * 4) + buffer.ui + 3);
        }

        /* PC was just loaded from context memory - verify before use */

        if (!vm_pc_ok(PC)) { cpu.State = MODEERROR_; return; }

        /* Opcode at PC resides in INSTRUCTION MEMORY (Flash), not in memory[] (which holds data) */

        if (vm_code_opcode(PC) == MODE_)
        {
            PC = cpu.R[8].ui;
        }

        if (!vm_pc_ok(PC)) { cpu.State = MODEERROR_; return; }

        cpu.CodeStatus = CONTINUE_PROGRAM;
        cpu.TimeOut = 0;        /* a new task slice starts here (also cancels a pending MODEPREEMPTWAIT_) */

        return;
    }
    /*
     * Saving shadow register values to memory if the status register code indicates a task change
     * */
    else if (cntxcode == SET_CONTEXT_TO_MEMORY)
    {
        if (cpu.mask > 60)
        {
            if (!mem_rd_ok(cpu.mask, 4u)) { cpu.State = MODEERROR_; return; }
            buffer.b[0] = mem_rd8(cpu.mask + 3);
            buffer.b[1] = mem_rd8(cpu.mask + 2);
            buffer.b[2] = mem_rd8(cpu.mask + 1);
            buffer.b[3] = mem_rd8(cpu.mask);
        }
        else
        {
            if (cpu.mask >= 32u) { cpu.State = MODEERROR_; return; }
            buffer.ui = cpu.R[cpu.mask].ui;
        }

/* Opcode at saved PC is read from instruction memory (Flash) */

        if (vm_pc_ok(cpu.executioncontext.R[9].ui) && vm_code_opcode(cpu.executioncontext.R[9].ui) == MODE_)
        {
            cpu.executioncontext.R[9].ui = cpu.R[8].ui;
        }
/* context is written to data memory only */

        if (!mem_wr_ok(buffer.ui, CONTEXT_REGISTERS * 4u)) { cpu.State = MODEERROR_; return; }

        for (int i = 0; i < CONTEXT_REGISTERS; i++)
        {
            memory[(i * 4) + buffer.ui]     = cpu.executioncontext.R[i].b[3];
            memory[(i * 4) + buffer.ui + 1] = cpu.executioncontext.R[i].b[2];
            memory[(i * 4) + buffer.ui + 2] = cpu.executioncontext.R[i].b[1];
            memory[(i * 4) + buffer.ui + 3] = cpu.executioncontext.R[i].b[0];
        }

        cpu.CodeStatus = CONTINUE_PROGRAM;
    }
    else if (cntxcode == GETSTATUS)
    {
        if (cpu.mask >= 32u) { cpu.State = MODEERROR_; return; }
        cpu.R[cpu.mask].ui = cpu.CodeStatus;
    }
    else if (cntxcode == SETSTATUS)
    {
        cpu.CodeStatus = cpu.mask;
    }
    else if (cntxcode == PSHR)
    {
        if (!vm_stack_ok(SP - 64u, 64u)) { cpu.State = MODEERROR_; return; }

        /* SP changes while the frame is being written: the R11 slot must hold SP as it was before PSHR
         * (POPR skips R9/R11 anyway, but a debugger reading the frame sees a correct value) */
        const uint32_t sp0 = SP;

        for (int i = 15; i >= 0; i--)
        {
            REGISTER r = cpu.R[i];
            if (i == 11) r.ui = sp0;
            memory[--SP] = r.b[0];
            memory[--SP] = r.b[1];
            memory[--SP] = r.b[2];
            memory[--SP] = r.b[3];
        }
    }
    else if (cntxcode == POPR)
    {
        if (!vm_stack_ok(SP, 64u)) { cpu.State = MODEERROR_; return; }

        uint32_t tmp_sp = SP;
        REGISTER tmp_regs[16];

        for (int i = 0; i <= 15; i++)
        {
            tmp_regs[i].b[3] = mem_rd8(tmp_sp++);
            tmp_regs[i].b[2] = mem_rd8(tmp_sp++);
            tmp_regs[i].b[1] = mem_rd8(tmp_sp++);
            tmp_regs[i].b[0] = mem_rd8(tmp_sp++);
        }

        for (int i = 0; i <= 15; i++)
        {
            if (i == 9 || i == 11) continue;
            cpu.R[i].ui = tmp_regs[i].ui;
        }

        SP = tmp_sp;
    }
    else
    {
        cpu.State = MODEERROR_;     /* unknown sub-command (6..15): never a silent NOP */
        return;
    }

    PC += 4;
}

/* Stack: SP/FP can be corrupted by user code (MOV/SUBI SP, RWCNTX GET), so every stack
 * operation checks bounds BEFORE access (vm_stack_ok: within data memory, not above STACK_TOP). Without this,
 * PUSH/CALL with an out-of-bounds SP would write outside vm_ram into unrelated MCU SRAM. On error, register
 * states remain unchanged (SP/FP/PC stay intact), and the VM enters MODEERROR. */

void PUSH(void) {
    buffer.ui = OP_A5;

    if (!vm_stack_ok(SP - 4u, 4u)) { cpu.State = MODEERROR_; return; }

    memory[SP-1] = cpu.R[ buffer.ui].b[0];
    memory[SP-2] = cpu.R[ buffer.ui].b[1];
    memory[SP-3] = cpu.R[ buffer.ui].b[2];
    memory[SP-4] = cpu.R[ buffer.ui].b[3];

    SP-=4;

    PC += 4;
}

void POP(void) {
    buffer.ui = OP_A5;

    if (!vm_stack_ok(SP, 4u)) { cpu.State = MODEERROR_; return; }

    cpu.R[buffer.ui].b[3] = mem_rd8(SP++);
    cpu.R[buffer.ui].b[2] = mem_rd8(SP++);
    cpu.R[buffer.ui].b[1] = mem_rd8(SP++);
    cpu.R[buffer.ui].b[0] = mem_rd8(SP++);

    PC += 4;
}

void CALL(void)
{
    if (!vm_stack_ok(SP - 8u, 8u)) { cpu.State = MODEERROR_; return; }

    memory[SP-4] = cpu.R[9].b[3];
    memory[SP-3] = cpu.R[9].b[2];
    memory[SP-2] = cpu.R[9].b[1];
    memory[SP-1] = cpu.R[9].b[0];

    memory[SP-8] = cpu.R[10].b[3];
    memory[SP-7] = cpu.R[10].b[2];
    memory[SP-6] = cpu.R[10].b[1];
    memory[SP-5] = cpu.R[10].b[0];

    SP-=8;

    FP = SP;

    if (dec.ui & (1<<23))
    { PC -= (IMMVAL23BIT << 2); }
    else {   PC +=(IMMVAL23BIT << 2);   }
}

void RET(void)
{
    const uint32_t frame = FP;

    if (!vm_stack_ok(frame, 8u)) { cpu.State = MODEERROR_; return; }

    REGISTER ret, savedfp;

    ret.b[3] = mem_rd8(frame+4);
    ret.b[2] = mem_rd8(frame+5);
    ret.b[1] = mem_rd8(frame+6);
    ret.b[0] = mem_rd8(frame+7);

    savedfp.b[3] = mem_rd8(frame);
    savedfp.b[2] = mem_rd8(frame+1);
    savedfp.b[1] = mem_rd8(frame+2);
    savedfp.b[0] = mem_rd8(frame+3);

    const uint32_t newpc = ret.ui + 4u;/* next instruction after CALL */

    if (ret.ui > 0xFFFFFFFBu || !vm_pc_ok(newpc)) { cpu.State = MODEERROR_; return; }

    SP = frame + 8u;
    FP = savedfp.ui;
    PC = newpc;
}
