/* ==================================================================================
 *  STM32G0 port: real-time clock. Implements VM/port/port_rtc.h.
 *
 *  Hardware (STM32G030F6P6, TSSOP20, datasheet DS12991 rev 3):
 *    32.768 kHz crystal between PC14-OSC32_IN (pin 2, shared pad with PB9) and
 *    PC15-OSC32_OUT (pin 3). A crystal with integrated load capacitors (or CL1 = CL2 per AN2867)
 *    is connected directly; NO series or parallel resistor (the datasheet forbids it).
 *    The firmware never configures PC14/PC15 as GPIO: with LSEON the pads belong to the oscillator.
 *    The pins are supplied through the RTC power switch: do not use them as outputs.
 *    There is no VBAT pin on this package (it is bonded to VDD/VDDA): the calendar survives
 *    resets, but NOT a power loss. After a power-up the time must be set again
 *    (Port_RtcStatus() has no PORT_RTC_ST_VALID bit then).
 *
 *  Clock source: LSE. If the crystal does not start within RTC_LSE_TIMEOUT_LOOPS and
 *  RTC_ALLOW_LSI_FALLBACK is 1, the internal LSI (about 32 kHz, +-5 %) is used so that the clock runs,
 *  and PORT_RTC_ST_LSI is reported. RTCSEL is write-once until a backup domain reset (RM0444), so the
 *  choice is made only on the first start after a power-up; to switch to a crystal fitted later, power-cycle
 *  the board.
 *
 *  Registers (RM0444): the PRER reset value 0x007F00FF (async 128, sync 256) is exactly 1 Hz for 32768 Hz,
 *  the format is 24 h, the shadow registers are used (reading TR locks DR until DR is read).
 * ================================================================================== */

#include "stm32g0xx.h"
#include "vm_port.h"
#include "port_rtc.h"

#ifndef RTC_LSE_DRIVE
#define RTC_LSE_DRIVE           0U           /* LSEDRV: 0 low (default), 1 medium-low, 2 medium-high, 3 high */
#endif
#ifndef RTC_LSE_TIMEOUT_LOOPS
#define RTC_LSE_TIMEOUT_LOOPS   12000000UL   /* about 1.3 s at 64 MHz (a loop is ~7 cycles) */
#endif
#ifndef RTC_ALLOW_LSI_FALLBACK
#define RTC_ALLOW_LSI_FALLBACK  1
#endif

#define RTC_MAGIC               0x57494133UL /* "WIA3" in TAMP->BKP0R: the time was set by the user */
#define RTC_PRER_DEFAULT        0x007F00FFUL
#ifndef RTC_WAIT_LOOPS
#define RTC_WAIT_LOOPS          200000UL     /* flags that need only a few RTC clock cycles */
#endif

static uint8_t rtc_fault;

/* ---- helpers ---- */
static uint32_t bcd(uint32_t v)            { return ((v / 10U) << 4) | (v % 10U); }
static uint32_t unbcd(uint32_t v)          { return ((v >> 4) & 0xFU) * 10U + (v & 0xFU); }

static uint8_t leap(uint32_t y)            { return (uint8_t)((y % 4U) == 0U); }      /* 2000..2099 only */
static uint8_t days_in_month(uint32_t y, uint32_t m)
{
    static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return (uint8_t)((m == 2U && leap(y)) ? 29U : d[m - 1U]);
}
/* 1 = Monday .. 7 = Sunday (Sakamoto) */
static uint8_t weekday(uint32_t y, uint32_t m, uint32_t d)
{
    static const uint8_t t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3U) y--;
    const uint32_t w = (y + y / 4U - y / 100U + y / 400U + t[m - 1U] + d) % 7U;   /* 0 = Sunday */
    return (uint8_t)(w == 0U ? 7U : w);
}

static uint8_t wait_flag(volatile uint32_t *reg, uint32_t mask, uint32_t value, uint32_t loops)
{
    while (loops--) {
        if ((*reg & mask) == value) return 1U;
    }
    return 0U;
}

static void rtc_unlock(void) { RTC->WPR = 0xCAU; RTC->WPR = 0x53U; }
static void rtc_lock(void)   { RTC->WPR = 0xFFU; }

/* ---- port_rtc.h ---- */
void Port_RtcInit(void)
{
    rtc_fault = 0U;

    RCC->APBENR1 |= RCC_APBENR1_PWREN | RCC_APBENR1_RTCAPBEN;
    PWR->CR1 |= PWR_CR1_DBP;                                  /* the backup domain (BDCR, RTC, TAMP) is writable */
    (void)PWR->CR1;

    if ((RCC->BDCR & RCC_BDCR_RTCSEL) == 0U) {
        /* First start after a power-up (or a backup domain reset): choose the clock source */
        RCC->BDCR = (RCC->BDCR & ~(RCC_BDCR_LSEDRV | RCC_BDCR_LSEBYP)) | ((RTC_LSE_DRIVE & 3UL) << RCC_BDCR_LSEDRV_Pos);
        RCC->BDCR |= RCC_BDCR_LSEON;
        if (wait_flag(&RCC->BDCR, RCC_BDCR_LSERDY, RCC_BDCR_LSERDY, RTC_LSE_TIMEOUT_LOOPS)) {
            RCC->BDCR |= RCC_BDCR_RTCSEL_0 | RCC_BDCR_RTCEN;                    /* 01 = LSE */
        } else {
            RCC->BDCR &= ~RCC_BDCR_LSEON;                                       /* no crystal: stop the oscillator */
#if RTC_ALLOW_LSI_FALLBACK
            RCC->CSR |= RCC_CSR_LSION;
            if (wait_flag(&RCC->CSR, RCC_CSR_LSIRDY, RCC_CSR_LSIRDY, RTC_WAIT_LOOPS))
                RCC->BDCR |= RCC_BDCR_RTCSEL_1 | RCC_BDCR_RTCEN;                /* 10 = LSI */
            else
                rtc_fault = 1U;
#else
            rtc_fault = 1U;
#endif
        }
    } else {
        /* Already configured: the oscillator of the chosen source must be running */
        if ((RCC->BDCR & RCC_BDCR_RTCSEL) == RCC_BDCR_RTCSEL_1) {              /* LSI */
            RCC->CSR |= RCC_CSR_LSION;
            if (!wait_flag(&RCC->CSR, RCC_CSR_LSIRDY, RCC_CSR_LSIRDY, RTC_WAIT_LOOPS)) rtc_fault = 1U;
        } else if ((RCC->BDCR & RCC_BDCR_RTCSEL) == RCC_BDCR_RTCSEL_0) {       /* LSE */
            RCC->BDCR |= RCC_BDCR_LSEON;
            if (!wait_flag(&RCC->BDCR, RCC_BDCR_LSERDY, RCC_BDCR_LSERDY, RTC_LSE_TIMEOUT_LOOPS)) rtc_fault = 1U;
        }
        RCC->BDCR |= RCC_BDCR_RTCEN;
    }

    if (!rtc_fault) {
        /* wait until the shadow registers are synchronised with the calendar */
        RTC->ICSR &= ~RTC_ICSR_RSF;
        if (!wait_flag(&RTC->ICSR, RTC_ICSR_RSF, RTC_ICSR_RSF, RTC_WAIT_LOOPS)) rtc_fault = 1U;
    }
}

uint8_t Port_RtcGet(PortRtcTime *t)
{
    if (rtc_fault) return 0U;

    const uint32_t tr = RTC->TR;          /* reading TR freezes DR (shadow registers) until DR is read */
    const uint32_t dr = RTC->DR;

    t->hour  = (uint8_t)unbcd((tr >> 16) & 0x3FU);
    t->min   = (uint8_t)unbcd((tr >> 8)  & 0x7FU);
    t->sec   = (uint8_t)unbcd(tr & 0x7FU);
    t->year  = (uint16_t)(2000U + unbcd((dr >> 16) & 0xFFU));
    t->month = (uint8_t)unbcd((dr >> 8) & 0x1FU);
    t->day   = (uint8_t)unbcd(dr & 0x3FU);
    t->wday  = (uint8_t)((dr >> 13) & 0x7U);
    return 1U;
}

uint8_t Port_RtcSet(const PortRtcTime *t)
{
    if (t->year < 2000U || t->year > 2099U || t->month < 1U || t->month > 12U || t->day < 1U ||
        t->day > days_in_month(t->year, t->month) || t->hour > 23U || t->min > 59U || t->sec > 59U) return 1U;
    if (rtc_fault) return 2U;

    const uint32_t y  = (uint32_t)t->year - 2000U;
    const uint32_t tr = (bcd(t->hour) << 16) | (bcd(t->min) << 8) | bcd(t->sec);
    const uint32_t dr = (bcd(y) << 16) | ((uint32_t)weekday(t->year, t->month, t->day) << 13) |
                        (bcd(t->month) << 8) | bcd(t->day);

    uint8_t ok = 0U;
    const uint32_t irq = Port_IrqSave();
    rtc_unlock();
    RTC->ICSR |= RTC_ICSR_INIT;
    if (wait_flag(&RTC->ICSR, RTC_ICSR_INITF, RTC_ICSR_INITF, RTC_WAIT_LOOPS)) {
        if (RTC->PRER != RTC_PRER_DEFAULT) {                  /* two writes: first the synchronous part */
            RTC->PRER = 0xFFU;
            RTC->PRER = RTC_PRER_DEFAULT;
        }
        RTC->CR &= ~RTC_CR_FMT;                               /* 24-hour format */
        RTC->TR = tr;
        RTC->DR = dr;
        ok = 1U;
    }
    RTC->ICSR &= ~RTC_ICSR_INIT;
    rtc_lock();
    Port_IrqRestore(irq);

    if (!ok) return 2U;
    TAMP->BKP0R = RTC_MAGIC;
    RTC->ICSR &= ~RTC_ICSR_RSF;                               /* the next read waits for the new values */
    (void)wait_flag(&RTC->ICSR, RTC_ICSR_RSF, RTC_ICSR_RSF, RTC_WAIT_LOOPS);
    return 0U;
}

uint8_t Port_RtcStatus(void)
{
    uint8_t st = 0U;
    if (rtc_fault) return PORT_RTC_ST_FAULT;
    if (TAMP->BKP0R == RTC_MAGIC) st |= PORT_RTC_ST_VALID;
    const uint32_t sel = RCC->BDCR & RCC_BDCR_RTCSEL;
    if (sel == RCC_BDCR_RTCSEL_0) st |= PORT_RTC_ST_LSE;
    else if (sel == RCC_BDCR_RTCSEL_1) st |= PORT_RTC_ST_LSI;
    return st;
}
