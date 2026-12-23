/* PORT TEMPLATE: interrupts, 1 ms timer, LED. Contract - VM/port/port_sys.h. */
#include "vm_port.h"

uint32_t Port_IrqSave(void)
{
    /* TODO: save the interrupt-enable state, disable interrupts, return the saved state
     *       (Cortex-M: state = __get_PRIMASK(); __disable_irq(); return state;) */
    return 0U;
}

void Port_IrqRestore(uint32_t state)
{
    (void)state;
    /* TODO: restore the state obtained from Port_IrqSave() (Cortex-M: __set_PRIMASK(state);) */
}

void Port_Tick1msStart(void)
{
    /* TODO: start a periodic 1 ms interrupt; call VM_Tick1ms() in its handler.
     *       May be called repeatedly - re-arm the timer without breaking anything. */
}

void indicate(void)
{
    /* TODO: toggle the LED (or leave empty) */
}
