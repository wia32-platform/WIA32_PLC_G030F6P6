/* STM32G0 port: independent watchdog IWDG (enabled by PLC_USE_IWDG in vm_port_cfg.h).
 * Feeding is the PORT_WDG_FEED() macro in vm_port_cfg.h, see VM/port/port_sys.h. */
#include "stm32g0xx.h"
#include "vm_port.h"
#include "platform_stm32g0.h"

void IO_WdgInit(void)
{
#if PLC_USE_IWDG
    IWDG->KR  = 0xCCCCU;                 /* start (LSI is enabled by hardware) */
    IWDG->KR  = 0x5555U;                 /* enable access to PR/RLR */
    IWDG->PR  = 3U;                      /* LSI(32 kHz)/32 = 1 kHz */
    IWDG->RLR = PLC_IWDG_MS;
    uint32_t t = 1000000U;
    while (IWDG->SR && --t) { }
    IWDG->KR  = 0xAAAAU;
#endif
}
