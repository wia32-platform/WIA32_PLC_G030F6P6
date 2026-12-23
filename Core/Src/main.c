/* STM32G0 port: entry point. Initialization sequence and kernel calls follow
 * the specification in VM/port/vm_port.h. The main VM loop (VM_Run) and 1 ms tick (VM_Tick1ms)
 * are platform-independent and reside in VM/src/vm_run.c. */

#include "main.h"
#include "port_rtc.h"

void SystemClock_Config(void);

int main(void)
{
  SystemClock_Config();

  Port_RtcInit();      /* LSE on PC14/PC15 (first start after power-up: up to ~1.3 s), then the calendar is readable */

  MX_GPIO_Init();
  ADC_Init();
  IO_WdgInit();
  HW_CRC_Init();
  STM32G0_UART_Init(19200);

  InitInstruction();

  initSystem();

  __enable_irq();

   VM_Run();
}

void SystemClock_Config(void)
{
    /* 1. PWR: voltage Range 1 (up to 64 MHz) */
    RCC->APBENR1 |= RCC_APBENR1_PWREN;
    PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS_Msk) | PWR_CR1_VOS_0; // Range 1 (0b01)
    while (PWR->SR2 & PWR_SR2_VOSF) {}

    /* 2. Flash wait states (2 wait states for 64 MHz in Range 1) */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY_Msk)
               | FLASH_ACR_LATENCY_1  // 2 WS ( 0x2  LATENCY[2:0])
               | FLASH_ACR_PRFTEN     // Prefetch enable
               | FLASH_ACR_ICEN;      // Instruction cache enable
    while ((FLASH->ACR & FLASH_ACR_LATENCY_Msk) != FLASH_ACR_LATENCY_1) {}
    /* 3. Enable HSI16 (no divider) */
    RCC->CR = (RCC->CR & ~RCC_CR_HSIDIV_Msk) | RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}

    /* 4. Disable the PLL before reconfiguring it */
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) {}

    /* 5. PLL (PLLCFGR = 0x30020802):
          - src: HSI16 (PLLSRC = 2)
          - PLLM = 1 (bits PLLM = 0)
          - PLLN = 8 (16 MHz / 1 * 8 = 128 MHz VCO)
          - PLLP = 2 (bits PLLP = 1 -> 128 / 2 = 64 MHz)
          - PLLR = 2 (bits PLLR = 1 -> 128 / 2 = 64 MHz, SYSCLK output)
          - PLLREN = 1 (enable the PLLR output)
    */
    RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_HSI          // HSI (0x2)
                 | (0U << RCC_PLLCFGR_PLLM_Pos)    // PLLM = /1
                 | (8U << RCC_PLLCFGR_PLLN_Pos)    // PLLN = x8
                 | (1U << RCC_PLLCFGR_PLLP_Pos)    // PLLP = /2
                 | (1U << RCC_PLLCFGR_PLLR_Pos)    // PLLR = /2
                 | RCC_PLLCFGR_PLLREN;

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {}

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE_Msk | RCC_CFGR_PPRE_Msk | RCC_CFGR_SW_Msk))| RCC_CFGR_SW_1;
    while ((RCC->CFGR & RCC_CFGR_SWS_Msk) != RCC_CFGR_SWS_1) {}
    SystemCoreClockUpdate();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
