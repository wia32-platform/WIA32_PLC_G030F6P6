/* PORT TEMPLATE: digital inputs/outputs. Contract - VM/port/port_io.h.
 * TODO: describe in this comment which MCU pin corresponds to which DIn/DOn. */
#include "vm_port.h"

void IO_HwInit(void)
{
    /* TODO: enable port clocks; DI - inputs; DO - outputs in the "off" state */
}

uint32_t IO_ReadInputsRaw(void)
{
    return 0U;                  /* TODO: bit n = 1 if DIn is active */
}

uint32_t IO_ReadOutputs(void)
{
    return 0U;                  /* TODO: bit n = 1 if DOn is on */
}

void IO_WriteOutputs(uint32_t v)
{
    (void)v;                    /* TODO: DOn = bit n; ignore bits >= DO_COUNT */
}

void IO_SetOutputs(uint32_t mask)
{
    (void)mask;                 /* TODO: turn on the outputs in mask (atomically) */
}

void IO_ClearOutputs(uint32_t mask)
{
    (void)mask;                 /* TODO: turn off the outputs in mask (atomically) */
}

void IO_ToggleOutputs(uint32_t mask)
{
    (void)mask;                 /* TODO: toggle the outputs in mask (atomically) */
}

void IO_OutputsOff(void)
{
    /* TODO: turn off all outputs (safe state; called repeatedly on a VM fault) */
}
