#ifndef PORT_UART_H
#define PORT_UART_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: UART (link to the IDE via the WIA protocol and Modbus RTU,
 *  string output from the VM program)
 *
 *  Reference: Platform/STM32G030F6P6/uart.c, template: Platform/Template/uart.c.
 *
 *  What the port does:
 *    1. Initializes the UART itself (8N1 baud rate, pins, clocks) - the core does not.
 *    2. Enables the receive interrupt and, in its handler, calls the CORE functions:
 *           Uart_RxByte(b)  - for every received byte;
 *           Uart_RxError()  - on a framing / noise / receiver overrun error.
 *       (declared in vm_port.h; frame parsing, timeouts and the Modbus end-of-frame
 *       detection by idle gap are done by the core itself, from VM_Tick1ms()).
 *    3. Implements sending a single byte - the function below.
 * ================================================================================== */

/**
 * Send one byte. Blocking: waits for the transmitter to become ready, but not forever.
 *
 * Called from the main loop (not from an interrupt). All longer transmissions
 * (protocol replies, Modbus, string output) are built by the core from calls to this
 * function (see uart_send_buf in ConnectInterface.c).
 *
 * @return 0  - the byte was accepted by the transmitter (it may not have left the line yet);
 *         -1 - timeout waiting for readiness, or an error. The core then aborts
 *              the current transmission.
 */
int uart_send_byte(uint8_t b);

#endif /* PORT_UART_H */
