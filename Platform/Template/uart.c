/* PORT TEMPLATE: UART. Contract - VM/port/port_uart.h.
 * UART initialization and the receive interrupt handler are written by the port (see main_template.c). */
#include "vm_port.h"

int uart_send_byte(uint8_t b)
{
    (void)b;
    /* TODO: wait for the transmitter to be ready (with a timeout), write the byte; 0 - success, -1 - timeout */
    return -1;
}
