/* ==================================================================================
 *  STM32G0 port: USART2 (PA2 = TX, PA3 = RX). Implements the VM/port/port_uart.h contract.
 *  Frame parsing is in the core (ConnectInterface.c); only registers are handled here.
 * ================================================================================== */
#include "stm32g0xx.h"
#include "vm_port.h"
#include "platform_stm32g0.h"

#define UART_TIMEOUT 100000u

#ifndef APB_CLK_HZ
#define APB_CLK_HZ 64000000u
#endif

void STM32G0_UART_Init(uint32_t baudrate)
{
    RCC->IOPENR  |= RCC_IOPENR_GPIOAEN;
    RCC->APBENR1 |= RCC_APBENR1_USART2EN;
    (void)RCC->APBENR1;
    GPIOA->MODER &= ~(GPIO_MODER_MODE2_Msk | GPIO_MODER_MODE3_Msk);
    GPIOA->MODER |=  (GPIO_MODER_MODE2_1   | GPIO_MODER_MODE3_1);
    GPIOA->OSPEEDR |= GPIO_OSPEEDR_OSPEED2_1;
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPD3_Msk;
    GPIOA->PUPDR |=  GPIO_PUPDR_PUPD3_0;
    GPIOA->AFR[0] &= ~(GPIO_AFRL_AFSEL2_Msk | GPIO_AFRL_AFSEL3_Msk);
    GPIOA->AFR[0] |=  ((1u << GPIO_AFRL_AFSEL2_Pos) | (1u << GPIO_AFRL_AFSEL3_Pos));

    USART2->CR1 = 0;
    USART2->CR2 = 0;
    USART2->CR3 = 0;

    USART2->BRR = (APB_CLK_HZ + (baudrate / 2u)) / baudrate;

    USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;

    /* The end of a Modbus frame (3.5-character gap) is detected by the core in Uart_Tick1ms() (from VM_Tick1ms). */
    USART2->CR1 = USART_CR1_TE |
                  USART_CR1_RE |
                  USART_CR1_RXNEIE_RXFNEIE |
                  USART_CR1_UE;

    NVIC_SetPriority(USART2_IRQn, 1);
    NVIC_EnableIRQ(USART2_IRQn);
}

int uart_send_byte(uint8_t b)
{
    volatile uint32_t t = UART_TIMEOUT;
    while (!(USART2->ISR & USART_ISR_TXE_TXFNF))
    {
        if (--t == 0)
            return -1;
    }
    USART2->TDR = b;
    return 0;
}

/* Called from USART2_IRQHandler (Core/Src/stm32g0xx_it.c) */
void Uart_RxIrq(void)
{
    uint32_t isr = USART2->ISR;
    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE))
    {
        USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
        Uart_RxError();                       /* core: ConnectInterface.c */
    }
    if (isr & USART_ISR_RXNE_RXFNE)
    {
        Uart_RxByte((uint8_t)USART2->RDR);    /* core: ConnectInterface.c */
    }
}
