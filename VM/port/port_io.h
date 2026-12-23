#ifndef PORT_IO_H
#define PORT_IO_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: digital inputs (DI) and outputs (DO)
 *
 *  Reference: Platform/STM32G030F6P6/gpio.c, template: Platform/Template/gpio.c.
 *
 *  Logical numbers are contiguous, starting from zero: bit n of a mask = DIn / DOn.
 *  Which physical MCU pin corresponds to which number is up to the port (the mapping
 *  table is in the comment at the top of the port's gpio.c). The counts are set in
 *  vm_port_cfg.h:
 *      DI_COUNT  (1..5)   number of digital inputs;
 *      DO_COUNT  (1..31)  number of digital outputs.
 *  The DI_COUNT <= 5 limit follows from the VM instruction set (EXTFN codes, see io.h).
 *
 *  Level "1" = input CLOSED / active, output ON. If your hardware is inverted
 *  (active-low), invert inside the port - the core and the VM program work only
 *  with logical values.
 *
 *  Debouncing, edge latches and input pulse counters are implemented by the CORE
 *  (io.c) on top of IO_ReadInputsRaw() - the port does not need to do this.
 *
 *  The port must ignore mask bits above DI_COUNT / DO_COUNT (return 0 when reading).
 * ================================================================================== */

/**
 * Configure the pins: DI as inputs (with the required pull), DO as outputs, immediately
 * in the INACTIVE state (all DO = 0, so there are no spurious activations at startup),
 * and unused pins in the lowest-power mode.
 *
 * This function is called by the core's IO_Init() (io.c); the port's main() calls
 * IO_Init() itself ONCE at startup. After IO_HwInit(), IO_Init() reads the inputs and
 * takes them as the initial state, so that no spurious edges occur at startup.
 */
void IO_HwInit(void);

/**
 * Read the inputs "as is", without filtering.
 *
 * Called from VM_Tick1ms() every 1 ms (in interrupt context) - must be short
 * and non-blocking.
 *
 * @return mask: bit n = 1 if DIn is active. Bits >= DI_COUNT = 0.
 */
uint32_t IO_ReadInputsRaw(void);

/**
 * Read the ACTUAL state of the outputs (what is currently on the pins / in the
 * output latches).
 *
 * @return mask: bit n = 1 if DOn is on. Bits >= DO_COUNT = 0.
 */
uint32_t IO_ReadOutputs(void);

/**
 * Write all outputs simultaneously (as far as the hardware allows): DOn = bit n of v.
 * @param v  new state of all DO; bits >= DO_COUNT are ignored.
 */
void IO_WriteOutputs(uint32_t v);

/** Turn on (DOn = 1) the outputs marked in mask. Do not touch the others. */
void IO_SetOutputs(uint32_t mask);

/** Turn off (DOn = 0) the outputs marked in mask. Do not touch the others. */
void IO_ClearOutputs(uint32_t mask);

/** Toggle the outputs marked in mask. Do not touch the others. */
void IO_ToggleOutputs(uint32_t mask);

/**
 * SAFE state: turn off ALL outputs (equivalent to IO_WriteOutputs(0)).
 *
 * The core calls this on a VM fault (MODEERROR) - and does so in a loop while the VM
 * stays in the fault state, so the call must be cheap and safe to repeat many times.
 */
void IO_OutputsOff(void);

/*  Requirement for all write functions (Write/Set/Clear/Toggle/OutputsOff):
 *  the operation must not lose changes made from an interrupt. If the outputs are
 *  written through a register with read-modify-write, protect it with
 *  Port_IrqSave()/Port_IrqRestore() (port_sys.h); if the MCU has atomic set/reset
 *  registers (such as BSRR on STM32), use them - that is the simplest option. */

#endif /* PORT_IO_H */
