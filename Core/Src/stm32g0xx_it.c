/* Interrupt service routines. The vector table and the default handlers are in startup.c. */
#include "main.h"
#include "stm32g0xx_it.h"

void NMI_Handler(void)
{
    while (1) {}
}

__attribute__((naked)) void HardFault_Handler(void)
{
    while (1) {}
}

void SVC_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
    VM_Tick1ms();                  /* core: VM time, I/O, UART timeouts, scheduler */
}

void USART2_IRQHandler(void)
{
    Uart_RxIrq();
}
