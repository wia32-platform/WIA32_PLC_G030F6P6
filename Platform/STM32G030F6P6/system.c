/* ==================================================================================
 *  STM32G0 port: interrupts and the 1 ms timer. Implements the VM/port/port_sys.h contract
 *  (the indicator LED indicate() is in gpio.c, the watchdog is in WDT.c and PORT_WDG_FEED()).
 * ================================================================================== */
#include "stm32g0xx.h"
#include "vm_port.h"

uint32_t Port_IrqSave(void)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

void Port_IrqRestore(uint32_t state)
{
    __set_PRIMASK(state);
}

/* SysTick = 1 kHz; the SysTick_Handler (Core/Src/stm32g0xx_it.c) calls VM_Tick1ms().
 * Calling it again is safe: SysTick_Config simply restarts the counter. */
void Port_Tick1msStart(void)
{
    SysTick_Config(SystemCoreClock / 1000U);
}
