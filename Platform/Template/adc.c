/* PORT TEMPLATE: analog inputs. Contract - VM/port/port_adc.h.
 * If the board has no ADC, leave the stubs as they are (the VM program will see zeros). */
#include "vm_port.h"

void ADC_Tick1ms(void)
{
    /* TODO: (called from the interrupt, keep it fast!) collect the scan result and start the next one */
}

uint16_t ADC_Get(uint8_t ai)
{
    (void)ai;
    return 0U;                  /* TODO: 0..4095 (12-bit); 0 for ai >= ADC_NUM_AI */
}

uint32_t ADC_GetMilliVolts(uint8_t ai)
{
    (void)ai;
    return 0U;                  /* TODO: mV at the pin; 0 for ai >= ADC_NUM_AI */
}

uint32_t ADC_GetVddaMilliVolts(void)
{
    return 3300U;               /* TODO: actual VDDA in mV, or the nominal value */
}
