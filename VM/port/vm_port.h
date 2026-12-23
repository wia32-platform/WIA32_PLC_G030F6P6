#ifndef VM_PORT_H
#define VM_PORT_H

/* ==================================================================================
 *  PORTING THE VM TO ANOTHER MICROCONTROLLER - start here
 *
 *  The VM core (VM/inc, VM/src) contains no MCU registers and includes no vendor
 *  headers. Everything the core needs from the hardware is declared in the headers of
 *  this folder; the implementations are written by the port author:
 *
 *      port_flash.h   Flash for the program image   -> flash.c
 *      port_uart.h    sending a byte over UART      -> uart.c
 *      port_io.h      digital inputs/outputs        -> gpio.c
 *      port_adc.h     analog inputs                 -> adc.c
 *      port_sys.h     interrupts, 1 ms timer,       -> system.c
 *                     LED, watchdog
 *
 *  How to make a port:
 *    1. Copy Platform/Template to Platform/<your_mcu>.
 *    2. Fill in vm_port_cfg.h (see the "Port parameters" section below).
 *    3. Implement the functions from the port_*.h headers (the template already has
 *       them as stubs that return "error"; each one is documented: what it does and
 *       what it returns).
 *    4. In main() and the interrupt handlers, make the calls listed in the section
 *       "What the port calls in the core" (example: Platform/Template/main_template.c).
 *    5. Add to the project: VM/src, Platform/<your_mcu>, and the include paths VM/inc,
 *       VM/port, Platform/<your_mcu>.
 *  The reference port is Platform/STM32G030F6P6.
 *
 *  Core assumptions (verified only on Cortex-M0+):
 *    - the CPU is 32-bit, little-endian, pointer = uint32_t (the LDPHY/SDPHY commands
 *      and R28 keep addresses in 32-bit VM registers);
 *    - the program image resides in memory-mapped Flash: the core executes code and reads
 *      image data through a pointer at address FLASH_IMG_START_ADDRESS;
 *    - the compiler is GCC/Clang (CPU.c uses __attribute__, vm_fetch uses
 *      __builtin_bswap32).
 * ================================================================================== */

#include <stdint.h>

/* Port file: found via the include path Platform/<port>/. */
#include "vm_port_cfg.h"

/* ----------------------------------------------------------------------------------
 *  Port parameters (set in vm_port_cfg.h)
 * ---------------------------------------------------------------------------------- */

/* REQUIRED - the build stops with a clear error without them */
#ifndef FLASH_IMG_START_ADDRESS
#error "vm_port_cfg.h: define FLASH_IMG_START_ADDRESS - start address of the image area (see port_flash.h)"
#endif
#ifndef FLASH_PAGE_SIZE_BYTES
#error "vm_port_cfg.h: define FLASH_PAGE_SIZE_BYTES - erase page size in bytes (see port_flash.h)"
#endif
#ifndef FLASH_IMG_PAGE_COUNT
#error "vm_port_cfg.h: define FLASH_IMG_PAGE_COUNT - number of pages for the image (see port_flash.h)"
#endif
#ifndef DI_COUNT
#error "vm_port_cfg.h: define DI_COUNT - number of digital inputs, 1..5 (see port_io.h)"
#endif
#ifndef DO_COUNT
#error "vm_port_cfg.h: define DO_COUNT - number of digital outputs, 1..31 (see port_io.h)"
#endif
#ifndef ADC_NUM_AI
#error "vm_port_cfg.h: define ADC_NUM_AI - number of analog inputs, 1..6 (see port_adc.h)"
#endif

/* OPTIONAL (default values):
 *   VM_RAM_SIZE_BYTES  size of the VM's virtual RAM (program data memory + stack), bytes.
 *                      Defaults to 4096 (set in CPU.h). Consumes the same amount of the
 *                      MCU's regular RAM.
 *   PORT_WDG_FEED()    "kick" the watchdog; empty by default (see port_sys.h).
 *   PORT_PHY_DENY_BEGIN / PORT_PHY_DENY_END
 *                      address window where writes by the SDPHY command are forbidden
 *                      (e.g. the Flash controller registers: a VM program must not erase
 *                      its own image). Not set by default. [BEGIN, END) - END is exclusive.
 *   PORT_PHY_WR_BEGIN / PORT_PHY_WR_END
 *                      address window where SDPHY is allowed at all; END is the last
 *                      valid word address (inclusive). Defaults to 0x40000000..0x5FFFFFFC -
 *                      the Cortex-M peripheral region. A write to any other address
 *                      is a VM fault.
 */
#ifndef PORT_WDG_FEED
#define PORT_WDG_FEED()   ((void)0)
#endif

/* ----------------------------------------------------------------------------------
 *  Functions implemented by the port
 * ---------------------------------------------------------------------------------- */
#include "port_flash.h"
#include "port_uart.h"
#include "port_io.h"
#include "port_adc.h"
#include "port_sys.h"

/* ----------------------------------------------------------------------------------
 *  What the port calls in the core
 *
 *  Sequence in the port's main():
 *      core/bus clock setup                           (port)
 *      enable clocks for ports, UART, ADC             (port)
 *      IO_Init();                                     (core: calls the port's IO_HwInit(); io.h)
 *      ADC, UART (baud rate!), watchdog init          (port)
 *      InitInstruction();                             (core: command table; CPU.h)
 *      initSystem();                                  (core: loads the image from Flash, starts;
 *                                                      calls Port_Tick1msStart() internally)
 *      enable interrupts                              (port)
 *      VM_Run();                                      (core: main loop, never returns)
 *
 *  In the port's interrupt handlers:
 *      1 ms timer         ->  VM_Tick1ms();
 *      UART byte received ->  Uart_RxByte(byte);
 *      UART receive error ->  Uart_RxError();
 * ---------------------------------------------------------------------------------- */

/**
 * VM main loop: state selection, instruction fetch and execution, watchdog feeding.
 * Never returns. Called from main() after initSystem() and after interrupts are enabled.
 */
void VM_Run(void);

/**
 * System time tick. Call from the periodic timer interrupt EXACTLY once per 1 ms.
 * Increments cpu.Time, polls the inputs/ADC, tracks UART timeouts and triggers task
 * preemption. Runs in interrupt context and is short.
 */
void VM_Tick1ms(void);

/**
 * A received UART byte. Call from the receive interrupt for EVERY received byte,
 * one at a time (read the byte from the data register and pass it here). The core
 * assembles frames itself (WIA protocol and Modbus RTU); it must not be called from
 * the main context - only from the interrupt.
 */
void Uart_RxByte(uint8_t byte);

/**
 * UART receive error (framing, noise, receiver overrun). Call from the interrupt;
 * the port clears the hardware error flags itself. The core discards the partially
 * assembled frame.
 */
void Uart_RxError(void);

void UART_TX(void);

#endif /* VM_PORT_H */
