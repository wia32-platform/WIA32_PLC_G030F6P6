#include "wia_vm.h"

uint8_t MODERUN (void){
     /* VM_VERIFY_ENABLE=1: no runtime checks, PC and opcodes are guaranteed by vm_verify_image() (see CPU.h, vm_fetch).
      * VM_VERIFY_ENABLE=0: PC and opcode are checked here. The instruction is fetched from Flash (instruction memory). */

#if !VM_VERIFY_ENABLE
     if (!vm_pc_ok(PC)) { cpu.State = MODEERROR_; return 0; }
#endif
     dec.ui = vm_fetch(PC);
#if !VM_VERIFY_ENABLE
     if (vm_instruction[dec.b[3]] == 0) { cpu.State = MODEERROR_; return 0; }
#endif
     vm_instruction[dec.b[3]]();

     return 0;
}

uint8_t MODETASKMANAGER (void){
       for(int i = 0; i < 16; i++)
       {
          cpu.executioncontext.R[i].i = cpu.R[i].i;
       }

        SP = STACK_TOP;
        FP = STACK_TOP;
       PC=RESET_HANDLER_ADDRESS;
       cpu.State=MODERUN_;
       cpu.CodeStatus = 2;

       return 1;
}
/* Handler for the MODEPREEMPTWAIT_ state: the quantum has expired but PC is in the core (PC <= R29, atomic).
 *  - TimeOut < R31: a new slice has started meanwhile (the scheduler restored a context) - cancel the request;
 *  - PC is back in task code - preempt right now;
 *  - otherwise return 0: VM_Run executes one more core instruction and asks again.
 * The state stays MODEPREEMPTWAIT_ unless an executed instruction (MODE, error, UART) replaced it. */
uint8_t MODEPREEMPTWAIT (void)
{
    if (cpu.TimeOut < cpu.R[31].ui)
    {
        cpu.State = MODERUN_;
        return 1;
    }
    if (PC > cpu.R[29].ui)
    {
        cpu.TimeOut = 0;
        return MODETASKMANAGER();
    }
    return 0;
}

/* Handler for the MODETASKMANAGER_ state set by SysTick_Handler (time-slice preemption).
 * SysTick decides based on PC BEFORE the next instruction, whereas State is set while the instruction
 * is already executing: if it is a CALL/JMP from task code into the kernel area (PC <= R29, e.g., into check routines),
 * by the time execution enters here PC is already in the kernel, where preemption is forbidden - the kernel is atomic.
 * In this case preemption is deferred: the state becomes MODEPREEMPTWAIT_ and the switch happens as soon as PC is back
 * in task code (not at the next tick: the tick can be phase-locked with the task loop).
 * UPDATE (MODE 3 from task code) skips this check and calls MODETASKMANAGER() directly. */

uint8_t MODEPREEMPT (void)
{
    if (PC <= cpu.R[29].ui)
    {
        cpu.TimeOut = cpu.R[31].ui;          /* the quantum is still expired (the tick has just zeroed TimeOut) */
        cpu.State = MODEPREEMPTWAIT_;
        return 1;
    }
    return MODETASKMANAGER();
}
uint8_t MODENOTASKS (void) { return 1; }

uint8_t UPDATE (void)
{
    return MODETASKMANAGER();
}

/* VM fault: PLC outputs go to the safe state and the VM stays in this state (the indicator blinks, see VM_Tick1ms). */
uint8_t MODEERROR (void)
{
    IO_OutputsOff();
    cpu.State = MODEERROR_;
    return 1;
}

uint8_t MODEUARTRX (void)
{
    Uart_Service();
    return 1;
}

uint8_t PROGRAM (void) { return 1; }
