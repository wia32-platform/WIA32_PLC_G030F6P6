#include "wia_vm.h"
#include "connectinterface.h"

/* ================================================================
 *  Main VM loop.
 *  Called from the port's main() after initSystem() and enabling interrupts.
 * ================================================================ */

void VM_Run(void)
{
    while (1)
    {
        PORT_WDG_FEED();

        /* A received frame must not depend on cpu.State alone: a task switch that was in progress when the RX
         * interrupt set MODEUARTRX_ overwrites it. The frame would never be served, and every later byte dropped. */
        if (frame_ready)
            Uart_Service();

        const uint32_t st = cpu.State;

        if (st)
        {
            if (((uint8_t (*)(void))cpu.States[st])())
            { continue; }
        }

        /* Instructions are fetched from Flash (instruction memory), data from vm_ram (data memory).
         * VM_VERIFY_ENABLE=1: hot path without runtime checks. Safety relies on the invariant
         * "PC is aligned and < vm_ro_end", guaranteed by vm_verify_image() at load time
         * (jump targets, code end, opcodes) plus vm_pc_ok() in JMP / RET / RWCNTX.
         * Every opcode in the image has a valid handler - no need to check for NULL.
         * VM_VERIFY_ENABLE=0: image was not verified, so PC and opcode are checked here. */

#if !VM_VERIFY_ENABLE
        if (!vm_pc_ok(PC))
        {
            cpu.State = MODEERROR_;
            continue;
        }
#endif
        dec.ui = vm_fetch(PC);
#if !VM_VERIFY_ENABLE
        if (vm_instruction[dec.b[3]] == 0)
        {
            cpu.State = MODEERROR_;
            continue;
        }
#endif

        vm_instruction[dec.b[3]]();
    }
}

/* ================================================================
 *  1 ms tick. Called by the port
 *  from a 1 ms timer interrupt.
 * ================================================================ */

void VM_Tick1ms(void)
{
    IO_Tick1ms();
    cpu.Time++;
    Uart_Tick1ms();
    cpu.TimeOut++;
    if(cpu.State==MODEERROR_){ if(cpu.Time%200==0){indicate();} }
    if (cpu.State || cpu.TimeOut < cpu.R[31].ui) return;
    if (PC <= cpu.R[29].ui)
    {
        /* The quantum expired inside the core (atomic). Do NOT just wait for the next tick: the tick and the
         * task loop can be phase-locked, so the next tick would land in the core again and again (a task then
         * keeps the CPU for hundreds of ms). Switch as soon as PC returns to task code (MODEPREEMPTWAIT). */
        cpu.State = MODEPREEMPTWAIT_;
        return;
    }
    cpu.State = MODETASKMANAGER_;
    cpu.TimeOut = 0;
}
