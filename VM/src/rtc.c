#include "wia_vm.h"
#include "port_rtc.h"

/* ==================================================================================
 *  EXTFN 63..69: real-time clock (the register is OP_A5 = Ra, in and out). See io.h.
 *  Packed formats (binary, not BCD):
 *    time: sec | min << 8 | hour << 16
 *    date: day | month << 8 | (year - 2000) << 16 | wday << 24      (wday 1 = Monday .. 7 = Sunday)
 *  Time zone / DST are not handled: the calendar holds whatever the user wrote into it.
 * ================================================================================== */

#ifdef PORT_HAS_RTC

/* days from 1970-01-01 to y-m-d (proleptic Gregorian, H. Hinnant) */
static int32_t days_from_civil(int32_t y, uint32_t m, uint32_t d)
{
    y -= (m <= 2U);
    const int32_t  era = y / 400;                                   /* y >= 1970 here */
    const uint32_t yoe = (uint32_t)(y - era * 400);
    const uint32_t doy = (153U * (m > 2U ? m - 3U : m + 9U) + 2U) / 5U + d - 1U;
    const uint32_t doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

static void civil_from_days(int32_t z, uint16_t *y, uint8_t *m, uint8_t *d)
{
    z += 719468;
    const int32_t  era = z / 146097;
    const uint32_t doe = (uint32_t)(z - era * 146097);
    const uint32_t yoe = (doe - doe / 1460U + doe / 36524U - doe / 146096U) / 365U;
    const uint32_t doy = doe - (365U * yoe + yoe / 4U - yoe / 100U);
    const uint32_t mp  = (5U * doy + 2U) / 153U;
    *d = (uint8_t)(doy - (153U * mp + 2U) / 5U + 1U);
    *m = (uint8_t)(mp < 10U ? mp + 3U : mp - 9U);
    *y = (uint16_t)(yoe + (uint32_t)era * 400U + (*m <= 2U));
}

void ExtfnRtc(uint8_t code)
{
    REGISTER   *a = &cpu.R[OP_A5];
    PortRtcTime t;

    if (code == EXT_RTC_STATUS) { a->ui = Port_RtcStatus(); return; }

    if (!Port_RtcGet(&t)) {                                         /* no clock: reads give 0, writes give 2 */
        a->ui = (code == EXT_RTC_SET_TIME || code == EXT_RTC_SET_DATE || code == EXT_RTC_SET_UNIX) ? 2U : 0U;
        return;
    }
    const uint32_t v = a->ui;

    switch (code)
    {
        case EXT_RTC_TIME:
            a->ui = (uint32_t)t.sec | ((uint32_t)t.min << 8) | ((uint32_t)t.hour << 16);
            break;
        case EXT_RTC_DATE:
            a->ui = (uint32_t)t.day | ((uint32_t)t.month << 8) | ((uint32_t)(t.year - 2000U) << 16) | ((uint32_t)t.wday << 24);
            break;
        case EXT_RTC_UNIX:
            a->ui = (uint32_t)days_from_civil(t.year, t.month, t.day) * 86400UL +
                    (uint32_t)t.hour * 3600UL + (uint32_t)t.min * 60UL + t.sec;
            break;
        case EXT_RTC_SET_TIME:
            t.sec = (uint8_t)v; t.min = (uint8_t)(v >> 8); t.hour = (uint8_t)(v >> 16);
            if ((v >> 24) != 0U) { a->ui = 1U; break; }
            a->ui = Port_RtcSet(&t);
            break;
        case EXT_RTC_SET_DATE:
            t.day = (uint8_t)v; t.month = (uint8_t)(v >> 8); t.year = (uint16_t)(2000U + ((v >> 16) & 0xFFU));
            a->ui = Port_RtcSet(&t);                                 /* wday (bits 24..31) is ignored and recomputed */
            break;
        case EXT_RTC_SET_UNIX:
        {
            if (v < 946684800UL || v > 4102444799UL) { a->ui = 1U; break; }   /* 2000-01-01 .. 2099-12-31 */
            const uint32_t days = v / 86400UL, rest = v % 86400UL;
            civil_from_days((int32_t)days, &t.year, &t.month, &t.day);
            t.hour = (uint8_t)(rest / 3600UL); t.min = (uint8_t)((rest % 3600UL) / 60UL); t.sec = (uint8_t)(rest % 60UL);
            a->ui = Port_RtcSet(&t);
            break;
        }
        default: break;
    }
}

#else   /* the port has no RTC */

void ExtfnRtc(uint8_t code)
{
    cpu.R[OP_A5].ui = (code == EXT_RTC_STATUS) ? 0x08U : 0U;         /* FAULT bit: no clock */
}

#endif
