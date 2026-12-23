#ifndef PORT_ADC_H
#define PORT_ADC_H

#include <stdint.h>

/* ==================================================================================
 *  PORT CONTRACT: analog inputs (AI)
 *
 *  Reference: Platform/STM32G030F6P6/adc.c (DMA scan + moving average),
 *  template:  Platform/Template/adc.c.
 *
 *  The number of inputs is set in vm_port_cfg.h: ADC_NUM_AI (1..6; the limit comes from
 *  the VM instruction set, see the EXTFN codes in io.h). AI numbers are contiguous,
 *  starting from zero; which pin maps to which number is up to the port.
 *
 *  If the board has no ADC, implement stub functions that return 0:
 *  the VM program will simply read zeros.
 *
 *  How the port acquires data is up to the port (polling, DMA, interrupt). The core only
 *  calls ADC_Tick1ms() once per millisecond and reads the ready values.
 * ================================================================================== */

/**
 * Service 1 ms tick. Called by the core from VM_Tick1ms() IN THE TIMER INTERRUPT,
 * so it must be short and non-blocking: typically it collects the result of the previous
 * scan and starts the next one. If the ADC runs on its own (continuously), it may be empty.
 */
void ADC_Tick1ms(void);

/**
 * Filtered input value in 12-bit ADC units.
 *
 * @param ai  input number, 0..ADC_NUM_AI-1
 * @return    0..4095 (full scale = 4095, even if the MCU's ADC has a different
 *            resolution - scale it in the port). Return 0 for ai >= ADC_NUM_AI.
 *            Returning 0 is acceptable if the first measurement has not completed yet.
 */
uint16_t ADC_Get(uint8_t ai);

/**
 * Voltage at the input pin, in millivolts, based on the actual reference voltage.
 *
 * @param ai  input number, 0..ADC_NUM_AI-1
 * @return    mV; return 0 for ai >= ADC_NUM_AI. If the actual VDDA cannot be measured,
 *            computing from the nominal value (e.g. 3300 mV) is acceptable.
 */
uint32_t ADC_GetMilliVolts(uint8_t ai);

/**
 * Supply voltage of the analog section (VDDA / reference), in millivolts.
 *
 * @return    mV. If it cannot be measured, return the nominal value (e.g. 3300).
 */
uint32_t ADC_GetVddaMilliVolts(void);

#endif /* PORT_ADC_H */
