/* ==================================================================================
 *  STM32G0 port: analog inputs, ADC1 12-bit. Implements the VM/port/port_adc.h contract.
 *
 *    AI0 = PA0 (ADC_IN0)   AI1 = PA1 (ADC_IN1)   AI2 = PB7 (ADC_IN11)
 *    + internal VREFINT (ADC_IN13) - for measuring the actual VDDA
 *  (STM32G030F6P6, TSSOP20; PB0..PB2 are bonded to the same pin as PA8 = DO1, so they are NOT used)
 *
 *  Operation: every 1 ms, VM_Tick1ms() starts one scan of all channels; the results are
 *  stored by DMA1 CH1 (the CPU does not wait for the ADC). Then a software filter is applied
 *  (moving average over 2^ADC_FILTER_SHIFT samples).
 * ================================================================================== */
#include "stm32g0xx.h"
#include "vm_port.h"
#include "platform_stm32g0.h"

#define ADC_FILTER_SHIFT    3U      /* 3 -> ~8 ms, 4 -> ~16 ms, 0 -> no filter */
#define ADC_MAX             4095U   /* 12 bits */
#define ADC_VDDA_DEFAULT_MV 3300U   /* until the first VREFINT measurement is available */

/* Factory VREFINT calibration: raw ADC value at VDDA = 3.0 V, 30  deg C (datasheet, table 6) */
#define VREFINT_CAL_ADDR   ((const volatile uint16_t *)0x1FFF75AAUL)
#define VREFINT_CAL_MV     3000UL

/* Scan channels. The scan runs in ascending channel-number order, and DMA stores the results in the same order. */
#define CH_AI0   0U    /* PA0  */
#define CH_AI1   1U    /* PA1  */
#define CH_AI2   11U   /* PB7  */
#define CH_VREF  13U   /* internal VREFINT */

#define CHSELR_MASK  ((1UL << CH_AI0) | (1UL << CH_AI1) | (1UL << CH_AI2) | (1UL << CH_VREF))

#define SEQ_LEN      4U
#define IDX_VREF     3U
static const uint8_t ai_to_idx[ADC_NUM_AI] = { 0U, 1U, 2U };

static volatile uint16_t dma_buf[SEQ_LEN];
static uint32_t acc[ADC_NUM_AI];
static volatile uint16_t filt[ADC_NUM_AI];
static volatile uint16_t rawv[ADC_NUM_AI];
static volatile uint16_t vdda_mv = ADC_VDDA_DEFAULT_MV;
static uint8_t adc_ok, adc_busy, primed, busy_ms;

static void delay_loops(volatile uint32_t n) { while (n--) { } }

void ADC_Init(void)
{
    adc_ok = 0U;

    RCC->AHBENR  |= RCC_AHBENR_DMA1EN;
    RCC->APBENR2 |= RCC_APBENR2_ADCEN;
    (void)RCC->APBENR2;

    /* --- DMA1 channel 1 <- ADC1 (request #5 in DMAMUX), 16-bit, non-circular (re-armed on every scan) --- */
    DMA1_Channel1->CCR   = 0U;
    DMA1_Channel1->CPAR  = (uint32_t)&ADC1->DR;
    DMA1_Channel1->CMAR  = (uint32_t)dma_buf;
    DMA1_Channel1->CNDTR = SEQ_LEN;
    DMA1_Channel1->CCR   = DMA_CCR_MINC | DMA_CCR_MSIZE_0 | DMA_CCR_PSIZE_0;
    DMAMUX1_Channel0->CCR = 5U;

    /* --- ADC1: clocked by PCLK/4 = 16 MHz (maximum for G0 is 35 MHz) --- */
    ADC1->CFGR2 = ADC_CFGR2_CKMODE_1;

    /* Enable the regulator and calibrate (ADEN = 0) */
    ADC1->CR = ADC_CR_ADVREGEN;
    delay_loops(4000U);                       /* tADCVREG_STUP = 20 us */
    ADC1->CR |= ADC_CR_ADCAL;
    uint32_t t = 1000000U;
    while ((ADC1->CR & ADC_CR_ADCAL) && --t) { }
    if (t == 0U) return;

    /* 12-bit, single scan over CHSELR, one DMA request per scan */
    ADC1->CFGR1  = ADC_CFGR1_DMAEN;
    ADC1->SMPR   = 7U;                        /* SMP1 = 160.5 cycles = 10 us: suitable for VREFINT and high-impedance sensors */
    ADC1->CHSELR = CHSELR_MASK;
    ADC->CCR    |= ADC_CCR_VREFEN;            /* connect VREFINT to the ADC */

    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    t = 1000000U;
    while (!(ADC1->ISR & ADC_ISR_ADRDY) && --t) { }
    if (t == 0U) return;

    adc_ok = 1U;
}

static void process(void)
{
    const uint16_t vref = dma_buf[IDX_VREF];
    if (vref != 0U)
    {
        uint32_t v = (VREFINT_CAL_MV * (uint32_t)(*VREFINT_CAL_ADDR)) / vref;
        if (v >= 1800UL && v <= 3600UL) vdda_mv = (uint16_t)v;
    }

    for (uint32_t i = 0U; i < ADC_NUM_AI; i++)
    {
        const uint16_t r = dma_buf[ai_to_idx[i]] & 0x0FFFU;
        rawv[i] = r;
        if (!primed) acc[i] = ((uint32_t)r) << ADC_FILTER_SHIFT;
        else         acc[i] = acc[i] - (acc[i] >> ADC_FILTER_SHIFT) + r;
        filt[i] = (uint16_t)(acc[i] >> ADC_FILTER_SHIFT);
    }
    primed = 1U;
}

void ADC_Tick1ms(void)
{
    if (!adc_ok) return;

    if (adc_busy)
    {
        if (!(ADC1->ISR & ADC_ISR_EOS))
        {
            if (++busy_ms > 5U)               /* scan stuck - stop and start over */
            {
                ADC1->CR |= ADC_CR_ADSTP;
                uint32_t t = 10000U;
                while ((ADC1->CR & ADC_CR_ADSTP) && --t) { }
                ADC1->ISR = ADC_ISR_EOS | ADC_ISR_EOC | ADC_ISR_OVR;
                adc_busy = 0U;
            }
            return;
        }
        ADC1->ISR = ADC_ISR_EOS | ADC_ISR_EOC | ADC_ISR_OVR;
        process();
        adc_busy = 0U;
    }

    /* Re-arm DMA and start the next scan */
    DMA1_Channel1->CCR  &= ~DMA_CCR_EN;
    DMA1->IFCR           = DMA_IFCR_CGIF1;
    DMA1_Channel1->CNDTR = SEQ_LEN;
    DMA1_Channel1->CCR  |= DMA_CCR_EN;
    ADC1->CR            |= ADC_CR_ADSTART;
    adc_busy = 1U;
    busy_ms  = 0U;
}

uint16_t ADC_Get(uint8_t ai)    { return (ai < ADC_NUM_AI) ? filt[ai] : 0U; }
uint16_t ADC_GetRaw(uint8_t ai) { return (ai < ADC_NUM_AI) ? rawv[ai] : 0U; }

uint32_t ADC_GetVddaMilliVolts(void) { return vdda_mv; }

uint32_t ADC_GetMilliVolts(uint8_t ai)
{
    return ((uint32_t)ADC_Get(ai) * (uint32_t)vdda_mv) / ADC_MAX;
}
