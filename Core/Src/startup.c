/*
 * Start-up code for the STM32G030F6P6 (Cortex-M0+): vector table and Reset_Handler.
 *
 * Reset_Handler sets up the C environment (.data copied from Flash, .bss cleared) and calls main().
 * There are no static constructors: the firmware is C only, and the linker script asserts it.
 * Every interrupt handler that the application does not define is an alias of Default_Handler.
 */
#include <stdint.h>
#include "stm32g0xx.h"

/* symbols from the linker script */
extern uint32_t _estack;
extern uint32_t _sidata, _sdata, _edata;
extern uint32_t _sbss, _ebss;

extern int  main(void);
extern void SystemInit(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

/* Cortex-M0+ core exceptions */
void NMI_Handler(void)       WEAK_DEFAULT;
void HardFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void)       WEAK_DEFAULT;
void PendSV_Handler(void)    WEAK_DEFAULT;
void SysTick_Handler(void)   WEAK_DEFAULT;

/* Peripheral interrupts of the STM32G030 */
void WWDG_IRQHandler(void)                   WEAK_DEFAULT;
void RTC_TAMP_IRQHandler(void)               WEAK_DEFAULT;
void FLASH_IRQHandler(void)                  WEAK_DEFAULT;
void RCC_IRQHandler(void)                    WEAK_DEFAULT;
void EXTI0_1_IRQHandler(void)                WEAK_DEFAULT;
void EXTI2_3_IRQHandler(void)                WEAK_DEFAULT;
void EXTI4_15_IRQHandler(void)               WEAK_DEFAULT;
void DMA1_Channel1_IRQHandler(void)          WEAK_DEFAULT;
void DMA1_Channel2_3_IRQHandler(void)        WEAK_DEFAULT;
void DMA1_Ch4_5_DMAMUX1_OVR_IRQHandler(void) WEAK_DEFAULT;
void ADC1_IRQHandler(void)                   WEAK_DEFAULT;
void TIM1_BRK_UP_TRG_COM_IRQHandler(void)    WEAK_DEFAULT;
void TIM1_CC_IRQHandler(void)                WEAK_DEFAULT;
void TIM3_IRQHandler(void)                   WEAK_DEFAULT;
void TIM14_IRQHandler(void)                  WEAK_DEFAULT;
void TIM16_IRQHandler(void)                  WEAK_DEFAULT;
void TIM17_IRQHandler(void)                  WEAK_DEFAULT;
void I2C1_IRQHandler(void)                   WEAK_DEFAULT;
void I2C2_IRQHandler(void)                   WEAK_DEFAULT;
void SPI1_IRQHandler(void)                   WEAK_DEFAULT;
void SPI2_IRQHandler(void)                   WEAK_DEFAULT;
void USART1_IRQHandler(void)                 WEAK_DEFAULT;
void USART2_IRQHandler(void)                 WEAK_DEFAULT;

/* The vector table lives at the start of Flash (the linker script puts .isr_vector first).
 * The first 16 entries are the core exceptions, the peripheral interrupt n follows at index 16 + n.
 * Entries that are not listed stay 0 (reserved). */
#define IRQ_VECTOR(n) [16 + (n)]

typedef void (*vector_t)(void);

__attribute__((section(".isr_vector"), used))
const vector_t g_vector_table[16 + 30] =
{
    [0]                       = (vector_t)&_estack,     /* initial stack pointer */
    [1]                       = Reset_Handler,
    [2]                       = NMI_Handler,
    [3]                       = HardFault_Handler,
    [11]                      = SVC_Handler,
    [14]                      = PendSV_Handler,
    [15]                      = SysTick_Handler,

    IRQ_VECTOR(WWDG_IRQn)                   = WWDG_IRQHandler,
    IRQ_VECTOR(RTC_TAMP_IRQn)               = RTC_TAMP_IRQHandler,
    IRQ_VECTOR(FLASH_IRQn)                  = FLASH_IRQHandler,
    IRQ_VECTOR(RCC_IRQn)                    = RCC_IRQHandler,
    IRQ_VECTOR(EXTI0_1_IRQn)                = EXTI0_1_IRQHandler,
    IRQ_VECTOR(EXTI2_3_IRQn)                = EXTI2_3_IRQHandler,
    IRQ_VECTOR(EXTI4_15_IRQn)               = EXTI4_15_IRQHandler,
    IRQ_VECTOR(DMA1_Channel1_IRQn)          = DMA1_Channel1_IRQHandler,
    IRQ_VECTOR(DMA1_Channel2_3_IRQn)        = DMA1_Channel2_3_IRQHandler,
    IRQ_VECTOR(DMA1_Ch4_5_DMAMUX1_OVR_IRQn) = DMA1_Ch4_5_DMAMUX1_OVR_IRQHandler,
    IRQ_VECTOR(ADC1_IRQn)                   = ADC1_IRQHandler,
    IRQ_VECTOR(TIM1_BRK_UP_TRG_COM_IRQn)    = TIM1_BRK_UP_TRG_COM_IRQHandler,
    IRQ_VECTOR(TIM1_CC_IRQn)                = TIM1_CC_IRQHandler,
    IRQ_VECTOR(TIM3_IRQn)                   = TIM3_IRQHandler,
    IRQ_VECTOR(TIM14_IRQn)                  = TIM14_IRQHandler,
    IRQ_VECTOR(TIM16_IRQn)                  = TIM16_IRQHandler,
    IRQ_VECTOR(TIM17_IRQn)                  = TIM17_IRQHandler,
    IRQ_VECTOR(I2C1_IRQn)                   = I2C1_IRQHandler,
    IRQ_VECTOR(I2C2_IRQn)                   = I2C2_IRQHandler,
    IRQ_VECTOR(SPI1_IRQn)                   = SPI1_IRQHandler,
    IRQ_VECTOR(SPI2_IRQn)                   = SPI2_IRQHandler,
    IRQ_VECTOR(USART1_IRQn)                 = USART1_IRQHandler,
    IRQ_VECTOR(USART2_IRQn)                 = USART2_IRQHandler,
};

/* The core loads SP from vector 0 before the first instruction, so this can be plain C. */
__attribute__((noreturn)) void Reset_Handler(void)
{
    SystemInit();

    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; )
        *dst++ = *src++;

    for (uint32_t *p = &_sbss; p < &_ebss; )
        *p++ = 0u;

    (void)main();

    for (;;) {}
}

/* An interrupt without a handler: stop here, the debugger sees the state of the failure. */
void Default_Handler(void)
{
    for (;;) {}
}
