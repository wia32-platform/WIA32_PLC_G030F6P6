#ifndef PORT_SYS_H
#define PORT_SYS_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: system functions
 *
 *  Reference: Platform/STM32G030F6P6/system.c (+ gpio.c, WDT.c),
 *  template:  Platform/Template/system.c.
 * ================================================================================== */

/**
 * Disable interrupts and return a token describing the previous state.
 * Nesting is allowed: a Save/Restore pair restores exactly the state that existed
 * BEFORE the call (rather than "enable unconditionally").
 *
 * Used by the core for short critical sections (read-and-clear of input latches,
 * UART frame reset). The sections last a few microseconds.
 *
 * @return an opaque value that must be passed to Port_IrqRestore().
 *         (Cortex-M: the PRIMASK value.)
 */
uint32_t Port_IrqSave(void);

/**
 * Restore the interrupt state saved by Port_IrqSave().
 * @param state  the value returned by the matching Port_IrqSave().
 */
void Port_IrqRestore(uint32_t state);

/**
 * Start a periodic interrupt once every 1 ms.
 * The handler of this interrupt MUST call VM_Tick1ms() (see vm_port.h) - VM time
 * (cpu.Time), the task scheduler, input debouncing, UART timeouts and ADC polling
 * all depend on it.
 *
 * Called from initSystem(), which runs not only at startup but also after every load
 * of a new program, so the function MUST be safe to call repeatedly (re-arm the timer
 * without breaking anything). The core does not enable interrupts globally: enabling
 * them (__enable_irq etc.) is done by the port's main().
 */
void Port_Tick1msStart(void);

/**
 * Toggle the indicator LED (blinks while a program is being received).
 * Indication only: if there is no LED, the function body may be empty.
 */
void indicate(void);

/* ----------------------------------------------------------------------------------
 *  Watchdog (optional)
 *
 *  The core calls  PORT_WDG_FEED();  on EVERY iteration of the VM main loop (i.e. very
 *  often), so it is a MACRO rather than a function: if there is no watchdog, it must
 *  expand to nothing and cost not a single cycle. It is defined in the port's
 *  vm_port_cfg.h, for example:
 *
 *      #define PORT_WDG_FEED()   (IWDG->KR = 0xAAAAU)     // watchdog present
 *      #define PORT_WDG_FEED()   ((void)0)                // no watchdog (default)
 *
 *  If the macro is not defined, vm_port.h substitutes the empty variant. The port
 *  initializes the watchdog itself, in its own main() (in the reference port -
 *  IO_WdgInit() in WDT.c).
 * ---------------------------------------------------------------------------------- */

#endif /* PORT_SYS_H */
