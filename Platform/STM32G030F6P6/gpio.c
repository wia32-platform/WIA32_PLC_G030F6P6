/* ==================================================================================
 *  STM32G0 port (STM32G030F6P6, WeAct Studio TSSOP20): discrete inputs/outputs.
 *  Implements the VM/port/port_io.h contract.
 *
 *  PLC-visible I/O (what PLC programs see):
 *    Discrete inputs   DI0..DI2 : PA5, PA6, PA7                  (input, pull-down)
 *    Discrete outputs  DO0..DO3 : PA8, PA11, PA12, PB6           (push-pull, external LEDs)
 *    Analog inputs     AI0..AI2 : PA0, PA1, PB7                  (analog mode, see adc.c)
 *
 *  Firmware-owned hardware (NOT part of the PLC I/O, not in DI_MASK/DO_MASK, never written by PLC programs):
 *    System LED        indicate : PA4                            (on-board LED)
 *    On-board button   HW_ButtonPressed() : PA15                 (input, no pull)
 *    Unchanged                  : USART2 PA2/PA3, SWDIO PA13, SWCLK PA14
 *
 *  The button sits on pin 19 of the TSSOP20 package, where the pads PA14 (SWCLK / BOOT0) and PA15 are bonded
 *  together. The firmware reads it through PA15 and never touches PA13/PA14 (MODER, PUPDR, AFR keep their reset
 *  values: SWD stays alive from the very first instruction, no startup delay is needed). PA15 is a plain input
 *  without a pull: it does not load SWCLK and does not fight the reset pull-down of PA14, which holds the pad low.
 *  While a debugger is connected the pad carries the SWCLK clock, so the button must not be polled then.
 *  Note: with the option bit nBOOT_SEL = 0 the pad is also BOOT0: a pressed button at reset starts the ST bootloader.
 *
 *  Pin mapping:
 *    DI: bit0=PA5, bit1=PA6, bit2=PA7
 *    DO: bit0=PA8, bit1=PA11, bit2=PA12, bit3=PB6
 * ================================================================================== */

#include "stm32g0xx.h"
#include "vm_port.h"
#include "io.h"                 /* DO_MASK (must be 0x0F: 4 outputs) */
#include "platform_stm32g0.h"

/* System LED on the WeAct Studio board */
#define GPIOA_LED_PIN   (1UL << 4)

/* Pin masks on GPIOA */
#define GPIOA_AI_PINS   ((1UL << 0) | (1UL << 1))
#define GPIOA_DI_PINS   ((1UL << 5) | (1UL << 6) | (1UL << 7))          /* PLC inputs DI0..DI2 */
#define GPIOA_BTN_PIN   (1UL << 15)                                     /* hardware button (not part of the PLC); pin 19 = PA14/SWCLK + PA15 */
#define GPIOA_DO_PINS   ((1UL << 8) | (1UL << 11) | (1UL << 12))        /* PLC outputs DO0..DO2 */

/* Pin masks on GPIOB */
#define GPIOB_AI_PINS   (1UL << 7)
#define GPIOB_DO_PINS   (1UL << 6)

/* Convert the logical mask DO0..DO2 to GPIOA port bits */
static inline uint32_t do_to_pa(uint32_t m)
{
    m &= DO_MASK;
    uint32_t pa = 0U;
    if (m & (1UL << 0)) pa |= (1UL << 8);   /* DO0 -> PA8  */
    if (m & (1UL << 1)) pa |= (1UL << 11);  /* DO1 -> PA11 */
    if (m & (1UL << 2)) pa |= (1UL << 12);  /* DO2 -> PA12 */
    return pa;
}

/* Convert the logical mask DO3 to GPIOB port bits */
static inline uint32_t do_to_pb(uint32_t m)
{
    m &= DO_MASK;
    return (m & (1UL << 3)) ? (1UL << 6) : 0U;  /* DO3 -> PB6 */
}

/* Convert the GPIOA and GPIOB port state to the logical mask DO0..DO3 */
static inline uint32_t ports_to_do(uint32_t pa, uint32_t pb)
{
    uint32_t m = 0U;
    if (pa & (1UL << 8))  m |= (1UL << 0);  /* PA8  -> DO0 */
    if (pa & (1UL << 11)) m |= (1UL << 1);  /* PA11 -> DO1 */
    if (pa & (1UL << 12)) m |= (1UL << 2);  /* PA12 -> DO2 */
    if (pb & (1UL << 6))  m |= (1UL << 3);  /* PB6  -> DO3 */
    return m & DO_MASK;
}

/* Set MODER mode (0: input, 1: output, 2: AF, 3: analog) for all pins in pins */
static void set_mode(GPIO_TypeDef *p, uint32_t pins, uint32_t mode)
{
    uint32_t m = p->MODER;
    for (uint32_t i = 0U; i < 16U; i++) {
        if (pins & (1UL << i)) {
            m = (m & ~(3UL << (2U * i))) | (mode << (2U * i));
        }
    }
    p->MODER = m;
}

static void set_pull(GPIO_TypeDef *p, uint32_t pins, uint32_t pull)   /* 0 none, 1 up, 2 down */
{
    uint32_t m = p->PUPDR;
    for (uint32_t i = 0U; i < 16U; i++) {
        if (pins & (1UL << i)) {
            m = (m & ~(3UL << (2U * i))) | (pull << (2U * i));
        }
    }
    p->PUPDR = m;
}

void MX_GPIO_Init(void)
{
    /* 1. Clock GPIOA and GPIOB (the STM32G030F6P6 has no GPIOD) */
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN;
    (void)RCC->IOPENR;

    /* 2. Peripheral initialization by the VM core (calls IO_HwInit). The SWD pins (PA13, PA14) are not touched,
          so no start-up delay for connecting an ST-LINK is needed. */
    IO_Init();

    /* 3. On-board indicator LED PA4 (push-pull, initially off) */
    GPIOA->BSRR     = GPIO_BSRR_BR4;
    GPIOA->OTYPER  &= ~GPIOA_LED_PIN;
    GPIOA->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED4_Msk;
    GPIOA->PUPDR   &= ~GPIO_PUPDR_PUPD4_Msk;
    GPIOA->MODER    = (GPIOA->MODER & ~GPIO_MODER_MODE4_Msk) | GPIO_MODER_MODE4_0;
}

uint32_t IO_ReadInputsRaw(void)
{
    const uint32_t a = GPIOA->IDR;
    return (((a >> 5) & 1UL) << 0) |    /* DI0 = PA5 */
           (((a >> 6) & 1UL) << 1) |    /* DI1 = PA6 */
           (((a >> 7) & 1UL) << 2);     /* DI2 = PA7 */
}

/* Board button (PA15, shares pin 19 with PA14/SWCLK): belongs to the firmware, not visible to PLC programs.
   1 = pressed. With a debugger attached the pin carries the SWCLK clock: do not poll the button then. */
uint8_t HW_ButtonPressed(void)
{
    return (uint8_t)((GPIOA->IDR >> 15) & 1UL);
}

void IO_HwInit(void)
{
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN;
    (void)RCC->IOPENR;

    /* --- GPIOB: all unused and shared pins (including PB7 for the ADC) in Analog mode --- */
    GPIOB->PUPDR = 0U;
    GPIOB->MODER = 0xFFFFFFFFUL;
    set_mode(GPIOB, GPIOB_AI_PINS, 3U);
    set_pull(GPIOB, GPIOB_AI_PINS, 0U);

    /* Digital output PB6 (DO3) on GPIOB */
    GPIOB->BSRR     = GPIOB_DO_PINS << 16;
    GPIOB->OTYPER  &= ~GPIOB_DO_PINS;
    GPIOB->OSPEEDR &= ~(3UL << (2U * 6U));
    set_pull(GPIOB, GPIOB_DO_PINS, 0U);
    set_mode(GPIOB, GPIOB_DO_PINS, 1U);

    /* --- GPIOA: configure only the pins that are needed, leave PA2/PA3 (UART), PA13 (SWDIO) and PA14 (SWCLK) alone --- */
    /* 1. Analog inputs PA0, PA1 */
    set_pull(GPIOA, GPIOA_AI_PINS, 0U);
    set_mode(GPIOA, GPIOA_AI_PINS, 3U);

    /* 2. PLC digital inputs PA5, PA6, PA7 (pull-down) */
    set_pull(GPIOA, GPIOA_DI_PINS, 2U);
    set_mode(GPIOA, GPIOA_DI_PINS, 0U);

    /* 2a. Hardware button PA15: input without pull (the reset pull on PA14 holds it low, SWCLK is not loaded) */
    set_pull(GPIOA, GPIOA_BTN_PIN, 0U);
    set_mode(GPIOA, GPIOA_BTN_PIN, 0U);

    /* 3. Digital outputs to the LEDs PA8, PA11, PA12 (push-pull, low) */
    GPIOA->BSRR    = GPIOA_DO_PINS << 16;
    GPIOA->OTYPER &= ~GPIOA_DO_PINS;
    for (uint32_t i = 0U; i < 16U; i++) {
        if (GPIOA_DO_PINS & (1UL << i)) {
            GPIOA->OSPEEDR &= ~(3UL << (2U * i));
        }
    }
    set_pull(GPIOA, GPIOA_DO_PINS, 0U);
    set_mode(GPIOA, GPIOA_DO_PINS, 1U);
}

uint32_t IO_ReadOutputs(void)
{
    return ports_to_do(GPIOA->ODR, GPIOB->ODR);
}

void IO_SetOutputs(uint32_t mask)
{
    GPIOA->BSRR = do_to_pa(mask);
    GPIOB->BSRR = do_to_pb(mask);
}

void IO_ClearOutputs(uint32_t mask)
{
    GPIOA->BSRR = do_to_pa(mask) << 16;
    GPIOB->BSRR = do_to_pb(mask) << 16;
}

void IO_WriteOutputs(uint32_t v)
{
    const uint32_t pa = do_to_pa(v);
    const uint32_t pb = do_to_pb(v);
    GPIOA->BSRR = pa | ((GPIOA_DO_PINS & ~pa) << 16);
    GPIOB->BSRR = pb | ((GPIOB_DO_PINS & ~pb) << 16);
}

void IO_OutputsOff(void)
{
    GPIOA->BSRR = GPIOA_DO_PINS << 16;
    GPIOB->BSRR = GPIOB_DO_PINS << 16;
}

void IO_ToggleOutputs(uint32_t mask)
{
    const uint32_t pa   = do_to_pa(mask);
    const uint32_t pb   = do_to_pb(mask);
    const uint32_t odra = GPIOA->ODR;
    const uint32_t odrb = GPIOB->ODR;
    GPIOA->BSRR = ((odra & pa) << 16) | (~odra & pa);
    GPIOB->BSRR = ((odrb & pb) << 16) | (~odrb & pb);
}

void indicate(void)
{
    GPIOA->BSRR = (GPIOA->ODR & GPIO_ODR_OD4) ? GPIO_BSRR_BR4 : GPIO_BSRR_BS4;
}
