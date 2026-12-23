#ifndef PORT_RTC_H
#define PORT_RTC_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: real-time clock (optional)
 *
 *  Reference: Platform/STM32G030F6P6/rtc.c.
 *  A port that has an RTC defines  PORT_HAS_RTC 1  in vm_port_cfg.h and implements the
 *  four functions below. Without PORT_HAS_RTC the EXTFN codes 63..69 return "no RTC".
 * ================================================================================== */

typedef struct {
    uint16_t year;     /* 2000..2099 */
    uint8_t  month;    /* 1..12 */
    uint8_t  day;      /* 1..31 */
    uint8_t  wday;     /* 1 = Monday .. 7 = Sunday (filled in by Port_RtcGet, ignored by Port_RtcSet) */
    uint8_t  hour;     /* 0..23 */
    uint8_t  min;      /* 0..59 */
    uint8_t  sec;      /* 0..59 */
} PortRtcTime;

/* Port_RtcStatus() bits */
#define PORT_RTC_ST_VALID   0x01u   /* the time was set at least once since the RTC domain was powered up */
#define PORT_RTC_ST_LSE     0x02u   /* clocked by the 32.768 kHz crystal (accurate) */
#define PORT_RTC_ST_LSI     0x04u   /* clocked by the internal RC (+-5 %, a fallback: the time drifts) */
#define PORT_RTC_ST_FAULT   0x08u   /* the RTC does not run (no clock, or the registers do not respond) */

/** Start the RTC clock and the calendar. Called once from main(), before interrupts are enabled.
 *  A cold start with a crystal can block for up to ~1.3 s; later resets return at once. */
void    Port_RtcInit(void);

/** Read the calendar. @return 1 = read, 0 = RTC fault (t is not changed).
 *  If the time was never set the calendar holds the reset value 2000-01-01 00:00:00;
 *  PORT_RTC_ST_VALID in Port_RtcStatus() tells the two cases apart. */
uint8_t Port_RtcGet(PortRtcTime *t);

/** Set the calendar (24 h). @return 0 = done, 1 = a field is out of range, 2 = RTC fault. */
uint8_t Port_RtcSet(const PortRtcTime *t);

/** @return PORT_RTC_ST_* bits. */
uint8_t Port_RtcStatus(void);

#endif /* PORT_RTC_H */
