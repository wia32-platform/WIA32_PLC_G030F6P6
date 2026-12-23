/* PORT TEMPLATE: entry point and interrupt handlers.
 * The call order and its meaning - VM/port/vm_port.h, section "What the port calls in the core".
 * The names of interrupt handlers and peripheral init functions are yours, specific to your MCU. */
#include "vm_port.h"
#include "CPU.h"        /* InitInstruction(), initSystem() */
#include "io.h"         /* IO_Init() */

static void Clock_Init(void)           { /* TODO: core and bus clocks */ }
static void Adc_Init(void)             { /* TODO: ADC (may be empty if there is no ADC) */ }
static void Uart_Init(uint32_t baud)   { (void)baud; /* TODO: UART 8N1 + enable the receive interrupt */ }
static void Wdg_Init(void)             { /* TODO: watchdog (optional) */ }
static void Irq_EnableAll(void)        { /* TODO: enable interrupts globally */ }

int main(void)
{
    Clock_Init();
    /* TODO: enable the I/O port clocks */
    IO_Init();                         /* core; calls the port's IO_HwInit() internally */
    Adc_Init();
    Uart_Init(19200);
    Wdg_Init();

    InitInstruction();                 /* core */
    initSystem();                      /* core; calls Port_Tick1msStart() internally */
    Irq_EnableAll();

    VM_Run();                          /* core; does not return */
    return 0;
}

/* 1 ms timer interrupt (started by Port_Tick1msStart) */
void Timer1ms_IRQHandler(void)
{
    /* TODO: clear the timer interrupt flag, if needed */
    VM_Tick1ms();
}

/* UART interrupt */
void Uart_IRQHandler(void)
{
    /* TODO:
     *   on framing error/noise/overrun: clear the hardware flags; Uart_RxError();
     *   on a received byte:             Uart_RxByte(byte from the data register);          */
}
