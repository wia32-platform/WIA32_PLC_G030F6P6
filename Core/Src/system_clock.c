/*
 * System clock bookkeeping: SystemCoreClock holds the current core clock in Hz.
 * The declarations come from the CMSIS device header (system_stm32g0xx.h).
 *
 * The clock itself is configured by the firmware (Platform/STM32G030F6P6/system.c);
 * SystemCoreClockUpdate() only reads the RCC registers back and computes the frequency.
 */
#include "stm32g0xx.h"

#ifndef HSE_VALUE
#define HSE_VALUE   8000000UL       /* external oscillator, Hz (not fitted on the reference board) */
#endif
#ifndef HSI_VALUE
#define HSI_VALUE   16000000UL      /* internal oscillator, Hz */
#endif
#ifndef LSI_VALUE
#define LSI_VALUE   32000UL
#endif
#ifndef LSE_VALUE
#define LSE_VALUE   32768UL
#endif

uint32_t SystemCoreClock = HSI_VALUE;       /* reset value: HSI16 / 1 */

/* AHB prescaler: HPRE codes 0b1000..0b1111 divide by 2, 4, 8, 16, 64, 128, 256, 512 */
static const uint8_t ahb_shift[8] = { 1, 2, 3, 4, 6, 7, 8, 9 };

void SystemInit(void)
{
    /* nothing to do: the vector table stays at the start of Flash, the clock is set up later by the firmware */
}

void SystemCoreClockUpdate(void)
{
    uint32_t clk;

    switch (RCC->CFGR & RCC_CFGR_SWS)
    {
        case RCC_CFGR_SWS_0:                    /* HSE */
            clk = HSE_VALUE;
            break;
        case RCC_CFGR_SWS_1:                    /* PLL: (source / M) * N / R */
        {
            const uint32_t cfg = RCC->PLLCFGR;
            const uint32_t m   = ((cfg & RCC_PLLCFGR_PLLM) >> RCC_PLLCFGR_PLLM_Pos) + 1UL;
            const uint32_t n   = (cfg & RCC_PLLCFGR_PLLN) >> RCC_PLLCFGR_PLLN_Pos;
            const uint32_t r   = ((cfg & RCC_PLLCFGR_PLLR) >> RCC_PLLCFGR_PLLR_Pos) + 1UL;
            const uint32_t src = ((cfg & RCC_PLLCFGR_PLLSRC) == RCC_PLLCFGR_PLLSRC) ? HSE_VALUE : HSI_VALUE;
            clk = (src / m) * n / r;
            break;
        }
        case (RCC_CFGR_SWS_1 | RCC_CFGR_SWS_0): /* LSI */
            clk = LSI_VALUE;
            break;
        case RCC_CFGR_SWS_2:                    /* LSE */
            clk = LSE_VALUE;
            break;
        default:                                /* HSI16 with its divider 1..128 */
            clk = HSI_VALUE >> ((RCC->CR & RCC_CR_HSIDIV) >> RCC_CR_HSIDIV_Pos);
            break;
    }

    const uint32_t hpre = (RCC->CFGR & RCC_CFGR_HPRE) >> RCC_CFGR_HPRE_Pos;
    if (hpre >= 8UL)
        clk >>= ahb_shift[hpre - 8UL];

    SystemCoreClock = clk;
}
